#include <pspkernel.h>
#include <pspgu.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <simulator/g3_draw.h>
#include <simulator/g3_handler.h>
extern "C" void *PSPNativeGUGetMemory(unsigned);
extern "C" void PSPNativeFatal(const char *);
extern "C" void PSPNativeGUTextureFence();
#include "g3_vtx.h"
#include "texture_reduction.h"
// Spear Pillar exceeds 2048 triangles in a single batch. A flush mid-list
// prevents geometry reuse, forcing the CPU to decode it again next frame.
#if defined(PSPOKE_FULLDEX)
static constexpr unsigned chunkCapacity = 4096 * 3;
#else
static constexpr unsigned chunkCapacity = 2048 * 3;
#endif
static GuVertex vertices[chunkCapacity] __attribute__((aligned(16)));
GuVertex *g3ChunkPtr = vertices;
unsigned g3ChunkLeft = chunkCapacity;
extern "C" void G3SIM_FlushArray();
extern "C" void G3SIM_ChunkAlloc() {
    G3SIM_FlushArray();
}
#ifdef PSPOKE_FULLDEX
bool captureCoverage;
static bool reducedCoverage;
static unsigned captureBatches;
#ifdef PSP_NATIVE_DEV
unsigned spearReducedFrames;
#endif
// A dense particle section precedes the sparse, fill-limited flashes.
// Keep the lower pass count stable across consecutive flashes to avoid flicker.
void FinishDisplayCapture(unsigned waitUs) {
    static bool sawDense;
    static unsigned sparseFrames;
    if (!captureCoverage || !captureBatches || captureBatches > 12)
        sparseFrames = 0;
    if (!captureCoverage) {
        sawDense = reducedCoverage = false;
    } else if (captureBatches > 12) {
        sawDense |= captureBatches >= 32;
        reducedCoverage = false;
    } else if (sawDense && captureBatches && !reducedCoverage) {
        // Anticipate sustained flashes without waiting for a missed deadline.
        // Ignore isolated gaps between bursts in the dense particle phase.
        reducedCoverage = ++sparseFrames >= 3 || waitUs >= 10000;
    }
    captureBatches = 0;
}
#ifdef PSP_NATIVE_DEV
unsigned spearPasses, spearBatches;
#endif
#endif
static bool rawMode = false;
static unsigned rawMatrixGen;
static ScePspFMatrix4 rawClip;
extern "C" const float *FieldClipMatrix() {
    return (const float *)&rawClip;
}
/* Display-list geometry cache support (frontend.cpp). While a list is being recorded the
   vertices it appends are the last g3RecCount entries of the chunk; any flush in between
   (matrix change, CPU-path polygon, texture change) invalidates the recording. */
unsigned g3RecCount = 0;
static bool recActive = false, recBroken = false;
static void ResetVertices() {
    if (recActive && g3RecCount)
        recBroken = true;
    g3ChunkPtr = vertices;
    g3ChunkLeft = chunkCapacity;
}
extern "C" void G3ListRecordBegin() {
    recActive = true;
    recBroken = false;
    g3RecCount = 0;
}
extern "C" int G3ListRecordEnd(unsigned *count, const GuVertex **verts) {
    recActive = false;
    *count = recBroken ? 0 : g3RecCount;
    *verts = recBroken ? nullptr : g3ChunkPtr - g3RecCount;
    return !recBroken;
}
static void DrawVertices(const GuVertex *v, unsigned count, bool copy);
extern "C" void G3ListReplay(const GuVertex *v, unsigned n) {
    if (n > g3ChunkLeft) {
        G3SIM_FlushArray();
        if (n > chunkCapacity) {
            DrawVertices(v, n, false);
            return;
        }
    } /* a list larger than the chunk is drawn from the cache */
    memcpy(g3ChunkPtr, v, n * sizeof(GuVertex));
    g3ChunkPtr += n;
    g3ChunkLeft -= n;
}
/* Direct draw from cache memory (16-byte aligned, written back once when stored): pending
   chunk vertices are flushed first so GE order is unchanged; the same texture/cull state
   applies as would have at the later flush (state changes always flush before applying). */
static void DrawVertices(const GuVertex *v, unsigned count, bool copy);
extern "C" void G3ListDrawDirect(const GuVertex *v, unsigned n) {
    if (g3ChunkPtr != vertices)
        G3SIM_FlushArray();
    DrawVertices(v, n, false);
}
/* Cache memory the GE may still be reading is freed only after the next sceGuSync. */
static void *pendingFree[256];
static unsigned pendingFreeN;
extern "C" void G3ListDeferFree(void *p) {
    if (!p)
        return;
    if (pendingFreeN == 256)
        PSPNativeGUTextureFence();
    pendingFree[pendingFreeN++] = p;
}
#ifdef OPT_GE_ASYNC
static unsigned pendingFreeHigh;
extern "C" unsigned G3ListPendingFreeHigh() {
    unsigned v = pendingFreeHigh;
    pendingFreeHigh = 0;
    return v;
}
extern "C" void G3ListPendingFreeDrain() {
    if (pendingFreeN > pendingFreeHigh)
        pendingFreeHigh = pendingFreeN;
    for (unsigned i = 0; i < pendingFreeN; i++)
        free(pendingFree[i]);
    pendingFreeN = 0;
}
#else
extern "C" void G3ListPendingFreeDrain() {
    for (unsigned i = 0; i < pendingFreeN; i++)
        free(pendingFree[i]);
    pendingFreeN = 0;
}
#endif
static bool cullEnabled = false, cullAll = false;
static int cullFront = GU_CW;
extern "C" {
u8 s_SIM_useWBuffer = 0;
void SIM_u16ToRGB(u16 c, u8 *r, u8 *g, u8 *b) {
    unsigned x = c & 31, y = (c >> 5) & 31, z = (c >> 10) & 31;
    *r = (x << 3) | (x >> 2);
    *g = (y << 3) | (y >> 2);
    *b = (z << 3) | (z >> 2);
}
static void APIENTRY NoDebug(GLenum, GLenum, GLuint, GLenum, GLsizei, const GLchar *) {}
static void APIENTRY GuEnable(GLenum c) {
    if (c == GL_CULL_FACE) {
        cullEnabled = true;
        sceGuEnable(GU_CULL_FACE);
    } else if (c == GL_DEPTH_TEST)
        sceGuEnable(GU_DEPTH_TEST);
}
static void APIENTRY GuDisable(GLenum c) {
    if (c == GL_CULL_FACE) {
        cullEnabled = false;
        sceGuDisable(GU_CULL_FACE);
    } else if (c == GL_DEPTH_TEST)
        sceGuDisable(GU_DEPTH_TEST);
}
static void APIENTRY GuCull(GLenum c) {
    cullAll = c == GL_FRONT_AND_BACK;
    cullFront = c == GL_FRONT ? GU_CCW : GU_CW;
    sceGuFrontFace(cullFront);
}
static int g3DepthFunc = GU_LEQUAL;
static void APIENTRY GuDepth(GLenum c) {
    g3DepthFunc = c == GL_LEQUAL ? GU_LEQUAL : GU_LESS;
    sceGuDepthFunc(g3DepthFunc);
}
PFNGLDEBUGMESSAGEINSERTPROC glad_glDebugMessageInsert = NoDebug;
PFNGLENABLEPROC glad_glEnable = GuEnable;
PFNGLDISABLEPROC glad_glDisable = GuDisable;
PFNGLCULLFACEPROC glad_glCullFace = GuCull;
PFNGLDEPTHFUNCPROC glad_glDepthFunc = GuDepth;
}
static unsigned channel(float f) {
    if (f < 0)
        f = 0;
    if (f > 1)
        f = 1;
    return unsigned(f * 255.0f + 0.5f);
}
extern "C" void G3SIM_AddVtx(G3SIM_Vertex_t *v) {
    unsigned count = (unsigned)(g3ChunkPtr - vertices);
    if (count == chunkCapacity)
        G3SIM_FlushArray(); /* full chunk: draw it and continue (see G3SIM_ChunkAlloc) */

    // libntr's current shader sets W=1; x/y already underwent CPU perspective divide.
    unsigned shift = TextureReduction::shift(s_texImageParam.textureSSize, s_texImageParam.textureTSize);
    *g3ChunkPtr++ = {v->s * (s_texImageParam.textureSSize >> shift),
                     v->t * (s_texImageParam.textureTSize >> shift),
                     channel(v->r) | (channel(v->g) << 8) | (channel(v->b) << 16) | (channel(v->a) << 24),
                     128.0f + v->x * 128.0f,
                     96.0f - v->y * 96.0f,
                     v->z * 32767.0f + 32768.0f};
    g3ChunkLeft--;
}
#include "texture_cache.inc"

#ifdef G3_STREAM_HASH
static unsigned streamHash = 2166136261u, streamVertices = 0;
static void TraceVertices(const GuVertex *p, unsigned count) {
    const unsigned *w = (const unsigned *)p;
    for (unsigned i = 0; i < count * 6; i++)
        streamHash = (streamHash ^ w[i]) * 16777619u;
    streamVertices += count;
}
extern "C" void PSPNativeVertexTrace(unsigned frame) {
    unsigned aux = 2166136261u;
    const unsigned *w = (const unsigned *)s_g3PolygonVerts;
    for (unsigned i = 0; i < sizeof(s_g3PolygonVerts) / 4; i++)
        aux = (aux ^ w[i]) * 16777619u;
    printf("[VERTEX-TRACE] frame=%u vertices=%u hash=%08x aux=%08x\n", frame, streamVertices, streamHash,
           aux);
}
#else
static void TraceVertices(const GuVertex *, unsigned) {}
#endif

extern "C" {
unsigned g3DrawUs = 0, g3DrawN = 0;
}
unsigned g3HwDrawAll = 0;
/* DS rendering order: all opaque polygons of a frame are drawn first, translucent ones after, in
   submission order, and translucent polygons do not write depth unless polygon attribute bit 11
   asks for it. Drawing in submission order instead let a translucent prop submitted before the
   ground blend against the black clear and then occlude the ground: solid black shade under
   signs and gates. Translucent batches are parked here with the GE state they need and drawn
   by G3SIM_FlushDeferred() at the end of the 3D frame (Present). */
extern "C" u8 s_SIM_transDepthWrite;
struct DeferredBatch {
    GuVertex *v;
    unsigned count;
    G3SIM_TexImageParam_t tex;
    u32 pltt;
    ScePspFMatrix4 clip;
    int depthFunc, front;
    bool cullOn, cullAll, raw, depthWrite, glow, fog;
#ifdef PSPOKE_SOULSILVER
    bool title;
#endif
};
#define DEFERRED_MAX 512
static DeferredBatch deferred[DEFERRED_MAX];
static unsigned deferredN, deferredHigh;
static bool replaying, batchDepthWrite;
#ifdef PSPOKE_SOULSILVER
// The game has returned from its title callback by the time Present
// submits translucent batches. Keep the scope of each original draw.
static bool replayTitle;
#endif
static void DrawVertices(const GuVertex *v, unsigned count, bool copy);
#ifdef PSPOKE_FULLDEX
extern bool battleWide3D, fieldWide3D;
extern int sceneWidth;
extern "C" bool FullDexFieldActive();
// Platinum field props and characters use 16x16 four-colour shadow masks
// with polygon opacity 9/31 and 18/31 respectively. Leave water, weather,
// UI and battle effects on the normal translucent path.
static bool FieldShadow(const DeferredBatch &d) {
    return FullDexFieldActive() && !d.depthWrite && d.tex.textureFormat == GX_TEXFMT_PLTT4 &&
           d.tex.textureSSize == 16 && d.tex.textureTSize == 16 &&
           (d.v[0].color == 0x4affffff || d.v[0].color == 0x94ffffff);
}
static bool drawingShadow, replayGlow;
static unsigned gymDensity;
static bool replayFog;
extern "C" void FullDexGymFog(unsigned density) {
    gymDensity = density;
}
// 253 marks fogged opaque surfaces. Lit surfaces keep 255. Resolve
// after translucent light cones, before menus and widescreen filtering.
extern "C" void FullDexResolveGymFog() {
    if (!gymDensity || !FullDexFieldActive())
        return;
    struct Point {
        unsigned color;
        short x, y, z;
    };
    unsigned color = 0x080808u | ((gymDensity * 255 + 64) / 128 << 24);
    Point *v = (Point *)PSPNativeGUGetMemory(sizeof(Point) * 2);
    v[0] = {color, 0, 0, 0};
    v[1] = {color, (short)sceneWidth, 192, 0};
    sceGuDisable(GU_TEXTURE_2D);
    sceGuDisable(GU_DEPTH_TEST);
    sceGuDisable(GU_ALPHA_TEST);
    sceGuDisable(GU_CULL_FACE);
    sceGuEnable(GU_BLEND);
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
    sceGuStencilFunc(GU_EQUAL, 253, 255);
    sceGuStencilOp(GU_KEEP, GU_KEEP, GU_KEEP);
    sceGuDrawArray(GU_SPRITES, GU_COLOR_8888 | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 2, 0, v);
}
extern "C" void FullDexParticlePass(int active) {
    G3SIM_FlushArray();
    particlePass = active != 0;
}
static bool BrightParticle(unsigned color) {
    unsigned r = color & 255, g = (color >> 8) & 255, b = (color >> 16) & 255;
    return particlePass && g3Luminous && (r >= 192 || g >= 192 || b >= 192);
}
extern "C" unsigned PSPNativeRenderFrameCount();
static unsigned evolutionGlowFrame = ~0u;
extern "C" void FullDexEvolutionGlow() {
    evolutionGlowFrame = PSPNativeRenderFrameCount();
}
#endif
extern "C" void G3SIM_FlushDeferred() {
    if (!deferredN)
        return;
    G3SIM_TexImageParam_t tex = s_texImageParam;
    u32 pltt = s_texPlttBase;
    bool cOn = cullEnabled, cAll = cullAll, raw = rawMode;
    int front = cullFront, df = g3DepthFunc;
    // No deferred draw changes the view or model matrices. Load the
    // identity pair once and only submit a new projection when it changes.
    const ScePspFMatrix4 *projection = nullptr;
    replaying = true;
    for (unsigned i = 0; i < deferredN; i++) {
        DeferredBatch &d = deferred[i];
        s_texImageParam = d.tex;
        s_texPlttBase = d.pltt;
        cullEnabled = d.cullOn;
        cullAll = d.cullAll;
        cullFront = d.front;
        if (d.cullOn)
            sceGuEnable(GU_CULL_FACE);
        else
            sceGuDisable(GU_CULL_FACE);
        sceGuFrontFace(d.front);
        g3DepthFunc = d.depthFunc;
        sceGuDepthFunc(d.depthFunc);
        if (d.raw) {
            if (!projection) {
                ScePspFMatrix4 id{};
                id.x.x = id.y.y = id.z.z = id.w.w = 1.0f;
                sceGuEnable(GU_CLIP_PLANES);
                sceGuSetMatrix(GU_VIEW, &id);
                sceGuSetMatrix(GU_MODEL, &id);
            }
            if (!projection || !G3FastEqual(projection, &d.clip, sizeof(d.clip)))
                sceGuSetMatrix(GU_PROJECTION, &d.clip);
            projection = &d.clip;
        }
        rawMode = d.raw;
        batchDepthWrite = d.depthWrite;
#ifdef PSPOKE_SOULSILVER
        replayTitle = d.title;
#endif
#ifdef PSPOKE_FULLDEX
        replayFog = d.fog;
        replayGlow = d.glow;
        drawingShadow = FieldShadow(d);
        // Deferred batches own a private copy. Fade it once at replay, leaving
        // the geometry cache and later frames untouched.
        if (drawingShadow)
            for (unsigned k = 0; k < d.count; k++) {
                unsigned &color = d.v[k].color;
                color = (color & 0xffffff) | (((color >> 24) * 2 / 3) << 24);
            }
#endif
        DrawVertices(d.v, d.count, false);
    }
#ifdef PSPOKE_FULLDEX
    drawingShadow = false;
#endif
    replaying = false;
    if (deferredN > deferredHigh)
        deferredHigh = deferredN;
    deferredN = 0;
    s_texImageParam = tex;
    s_texPlttBase = pltt;
    cullEnabled = cOn;
    cullAll = cAll;
    cullFront = front;
    g3DepthFunc = df;
    rawMode = raw;
    rawMatrixGen = 0;
    if (cOn)
        sceGuEnable(GU_CULL_FACE);
    else
        sceGuDisable(GU_CULL_FACE);
    sceGuFrontFace(front);
    sceGuDepthFunc(df);
}
extern "C" unsigned G3SIM_DeferredHighWater() {
    unsigned h = deferredHigh;
    deferredHigh = 0;
    return h;
}
#ifdef PSPOKE_SOULSILVER
extern "C" int ssTitleRendering;

static bool caveMask;
extern "C" void SSCaveMask(int active) {
    G3SIM_FlushArray();
    caveMask = active != 0;
}

// The title's sea mesh crosses the eye plane. The GE can discard an
// entire triangle when one projected vertex exceeds its coordinate range.
// Clip in object space against homogeneous planes, leaving room outside
// the viewport for the GE to rasterize the original perspective and depth.
static unsigned ClipTitleSea(const GuVertex *src, unsigned count, GuVertex *dst) {
    const float *m = reinterpret_cast<const float *>(&rawClip);
    float planes[5][4];
    for (unsigned plane = 0; plane < 5; ++plane) {
        const unsigned axis = plane / 2;
        const float sign = (plane & 1) ? -1.0f : 1.0f;
        const float margin = plane == 4 ? 1.0f : 2.0f;
        for (unsigned j = 0; j < 4; ++j)
            planes[plane][j] = margin * m[4 * j + 3] + sign * m[4 * j + axis];
    }
    unsigned written = 0;
    for (unsigned i = 0; i < count; i += 3) {
        GuVertex poly[2][8];
        memcpy(poly[0], src + i, 3 * sizeof(GuVertex));
        unsigned n = 3;
        for (unsigned plane = 0; plane < 5 && n >= 3; ++plane) {
            const float *p = planes[plane];
            auto distance = [&](const GuVertex &v) {
                return v.x * p[0] + v.y * p[1] + v.z * p[2] + p[3];
            };
            const GuVertex *in = poly[plane & 1];
            GuVertex *out = poly[1 - (plane & 1)];
            unsigned next = 0;
            unsigned prev = n - 1;
            float a = distance(in[prev]);
            for (unsigned k = 0; k < n; ++k) {
                float b = distance(in[k]);
                if ((a < 0) != (b < 0)) {
                    // Always start at the inside endpoint so adjacent
                    // triangles generate identical shared intersections.
                    const auto &u = in[a < 0 ? k : prev];
                    const auto &v = in[a < 0 ? prev : k];
                    float t = a < 0 ? b / (b - a) : a / (a - b);
                    auto mix = [t](float x, float y) { return x + t * (y - x); };
                    unsigned color = u.color;
                    if (color != v.color) {
                        color = 0;
                        for (unsigned shift = 0; shift < 32; shift += 8)
                            color |= unsigned(mix((u.color >> shift) & 255, (v.color >> shift) & 255) + 0.5f) << shift;
                    }
                    out[next++] = {mix(u.u, v.u), mix(u.v, v.v), color,
                                   mix(u.x, v.x), mix(u.y, v.y), mix(u.z, v.z)};
                }
                if (b >= 0)
                    out[next++] = in[k];
                prev = k;
                a = b;
            }
            n = next;
        }
        for (unsigned k = 2; k < n; ++k) {
            dst[written++] = poly[1][0];
            dst[written++] = poly[1][k - 1];
            dst[written++] = poly[1][k];
        }
    }
    return written;
}
#endif
static void DrawVertices(const GuVertex *v, unsigned count, bool copy) {
    if (!count || (cullEnabled && cullAll))
        return;
#ifdef PSP_NATIVE_G3_STATS
    unsigned t0 = sceKernelGetSystemTimeLow();
#elif defined(PSP_NATIVE_G3_HWPROF)
    bool drawS = ((++g3HwDrawAll) & 7) == 0;
    unsigned t0 = drawS ? sceKernelGetSystemTimeLow() : 0;
#endif
#ifdef PSPOKE_SOULSILVER
#ifdef PSPOKE_FULLDEX
    // The cave mask has a textured opening inside a black skirt. Extend
    // its outer rim only, preserving the opening and animated Flash scale.
    // Display lists can point into the model cache, so edit a private copy.
    if (caveMask && fieldWide3D && rawMode && !replaying) {
        auto *mask = (GuVertex *)PSPNativeGUGetMemory(count * sizeof(GuVertex));
        memcpy(mask, v, count * sizeof(GuVertex));
        for (unsigned i = 0; i < count; ++i) {
            if (mask[i].x == 5.0f || mask[i].x == -5.0f)
                mask[i].x *= 2.5f;
            if (mask[i].y == 3.5f || mask[i].y == -3.5f)
                mask[i].y *= 2.0f;
        }
        v = mask;
        copy = false;
    }
#endif
    // The repeating 128x128 floor crosses the camera. The 8x128
    // backdrop behind it only supplies a flat colour at the bottom.
    constexpr unsigned floorVertices = 106 * 3;
    const auto &tex = s_texImageParam;
    if (ssTitleRendering && rawMode && !replaying && count == floorVertices &&
        tex.textureFormat == GX_TEXFMT_PLTT16 && tex.textureSSize == 128 &&
        tex.textureTSize == 128 && tex.repeatS && tex.repeatT) {
        // Five planes add at most five vertices per triangle.
        static GuVertex clipped[floorVertices * 6];
        count = ClipTitleSea(v, count, clipped);
        if (!count)
            return;
        v = clipped;
        copy = true;
    }
#endif
    BindTexture();
    TraceVertices(v, count);
    const int vtype =
        GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | (rawMode ? GU_TRANSFORM_3D : GU_TRANSFORM_2D);
    /* The 3D buffer's alpha channel is the PSP stencil. Opaque batches stamp 255 (unchanged).
       Translucent batches (polygon alpha < 31, or texels with partial alpha) must leave DS-style
       coverage there instead, otherwise the 2D compositor pastes them as opaque colour that was
       blended against the black clear (dark rays/flashes in battle effects). Colour pass keeps
       the stencil; then 8 stencil-only passes quantise fragment alpha and keep the maximum
       (stencil GREATER + REPLACE), matching the DS rule alpha = max(src, dst). The colour
       already holds src*a (+ dst*(1-a)), i.e. premultiplied; Draw3DLayer composites with ONE. */
    const bool translucent = ((v[0].color >> 24) != 255) || g3TexPartialAlpha;
    if (translucent && !replaying && deferredN < DEFERRED_MAX) {
        GuVertex *m = (GuVertex *)PSPNativeGUGetMemory(sizeof(GuVertex) * count);
        memcpy(m, v, sizeof(GuVertex) * count);
        DeferredBatch &d = deferred[deferredN++];
        d.v = m;
        d.count = count;
        d.tex = s_texImageParam;
        d.pltt = s_texPlttBase;
#ifdef PSPOKE_SOULSILVER
        d.title = ssTitleRendering;
#endif
        d.clip = rawClip;
        d.depthFunc = g3DepthFunc;
        d.front = cullFront;
#ifdef PSPOKE_FULLDEX
        d.fog = s_curPolygonAttr.fogEnable;
        d.glow = BrightParticle(v[0].color);
#endif
        d.cullOn = cullEnabled;
        d.cullAll = cullAll;
        d.raw = rawMode;
        d.depthWrite = s_SIM_transDepthWrite != 0;
        return;
    }
    // Deferred batches already own a GU copy. Only immediate draws need this one.
    const GuVertex *submitted = v;
    if (copy) {
        GuVertex *m = (GuVertex *)PSPNativeGUGetMemory(sizeof(GuVertex) * count);
        memcpy(m, v, sizeof(GuVertex) * count);
        submitted = m;
    }
#ifdef PSPOKE_FULLDEX
    // Pretransformed vertices bypass the viewport. Shift only the submitted
    // copy, leaving cached display lists in DS coordinates.
    if ((battleWide3D || fieldWide3D) && !rawMode) {
        GuVertex *m = const_cast<GuVertex *>(submitted);
        if (!copy && !replaying) {
            m = (GuVertex *)PSPNativeGUGetMemory(sizeof(GuVertex) * count);
            memcpy(m, v, sizeof(GuVertex) * count);
        }
        for (unsigned i = 0; i < count; i++)
            m[i].x = fieldWide3D ? m[i].x * (sceneWidth / 256.0f) : m[i].x + 64;
        submitted = m;
    }
#endif
    const bool depthWrite = replaying ? batchDepthWrite : (s_SIM_transDepthWrite != 0);
#ifdef PSPOKE_FULLDEX
    if (gymDensity && FullDexFieldActive()) {
        bool fog = replaying ? replayFog : s_curPolygonAttr.fogEnable;
        if (translucent && !depthWrite)
            sceGuDepthMask(GU_TRUE);
        if (drawingShadow)
            sceGuStencilOp(GU_KEEP, GU_KEEP, GU_KEEP);
        else
            sceGuStencilFunc(GU_ALWAYS, fog ? 253 : 255, 255);
        sceGuDrawArray(GU_TRIANGLES, vtype, count, nullptr, submitted);
        sceGuStencilFunc(GU_ALWAYS, 255, 255);
        sceGuStencilOp(GU_KEEP, GU_KEEP, GU_REPLACE);
        sceGuDepthMask(GU_FALSE);
        return;
    }
#endif
    if (!translucent) {
        sceGuDrawArray(GU_TRIANGLES, vtype, count, nullptr, submitted);
    }
#ifdef PSPOKE_FULLDEX
    else if ((replaying ? replayGlow : BrightParticle(v[0].color)) ||
             (replaying && s_texImageParam.textureFormat == GX_TEXFMT_A5I3 &&
              s_texImageParam.textureSSize == 16 && s_texImageParam.textureTSize == 16 &&
              evolutionGlowFrame == PSPNativeRenderFrameCount())) {
        // Add light particles and the original evolution glow to the scene
        // with the original animated alpha, preserving the layer underneath.
        sceGuDepthMask(GU_TRUE);
        sceGuStencilOp(GU_KEEP, GU_KEEP, GU_KEEP);
        sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_FIX, 0xffffff, 0xffffff);
        sceGuDrawArray(GU_TRIANGLES, vtype, count, nullptr, submitted);
        // Mark previously empty pixels just above the compositor's alpha
        // cutoff. Preserve coverage on the Pokemon and overlapping particles.
        sceGuPixelMask(0x00ffffff);
        sceGuStencilFunc(GU_GREATER, 1, 255);
        sceGuStencilOp(GU_KEEP, GU_KEEP, GU_REPLACE);
        sceGuDrawArray(GU_TRIANGLES, vtype, count, nullptr, submitted);
        sceGuPixelMask(0);
        sceGuStencilFunc(GU_ALWAYS, 255, 255);
        sceGuDepthMask(GU_FALSE);
        sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
    } else if (drawingShadow) {
        // Mark shadowed opaque pixels with stencil 254. Overlapping quads must
        // not darken the same ground twice. The next frame clears the stencil.
        sceGuTexFilter(GU_LINEAR, GU_LINEAR);
        sceGuDepthMask(GU_TRUE);
        sceGuStencilFunc(GU_EQUAL, 255, 255);
        sceGuStencilOp(GU_KEEP, GU_KEEP, GU_KEEP);
        sceGuDrawArray(GU_TRIANGLES, vtype, count, nullptr, submitted);
        // Keep stencil writes separate from colour blending on PPSSPP.
        sceGuPixelMask(0x00ffffff);
        sceGuStencilFunc(GU_LESS, 254, 255); // 254 < existing coverage, opaque ground only
        sceGuStencilOp(GU_KEEP, GU_KEEP, GU_REPLACE);
        sceGuDrawArray(GU_TRIANGLES, vtype, count, nullptr, submitted);
        sceGuPixelMask(0);
        sceGuStencilFunc(GU_ALWAYS, 255, 255);
        sceGuStencilOp(GU_KEEP, GU_KEEP, GU_REPLACE);
        sceGuDepthMask(GU_FALSE);
        sceGuTexFilter(GU_NEAREST, GU_NEAREST);
    }
#endif
    else {
#if defined(PSPOKE_SOULSILVER) && defined(PSPOKE_FULLDEX)
        unsigned coverageMask = 255;
        // Field water and decals often use a single polygon alpha and
        // a cutout texture. Nearest sampling yields either zero or that
        // alpha. Only the highest passing stencil replacement survives.
        // Include the adjacent bin at a rounding boundary on the GE.
        if (fieldWide3D && !captureCoverage && !g3TexPartialAlpha && !drawingShadow) {
            const unsigned alpha = v[0].color >> 24;
            bool uniform = true;
            for (unsigned i = 1; i < count; ++i)
                if ((v[i].color >> 24) != alpha) {
                    uniform = false;
                    break;
                }
            if (uniform) {
                const unsigned low = (alpha + 14) >> 5;
                const unsigned high = (alpha + 18) >> 5;
                coverageMask = high ? 1u << (high - 1) : 0;
                if (low && low != high)
                    coverageMask |= 1u << (low - 1);
            }
        }
        if ((replaying ? replayTitle : ssTitleRendering) && !captureCoverage && boundTexture &&
            boundTexture->titleCoverage) {
            // GREATER + REPLACE leaves the maximum passing stencil value.
            // With full vertex alpha only the highest bin per texel matters.
            // Fading can lower alpha into any earlier bin, so retain them all.
            coverageMask = boundTexture->titleCoverage;
            bool binary = boundTexture->titleBinaryAlpha;
            for (unsigned i = 0; i < count; ++i) {
                if ((v[i].color >> 24) != 255) {
                    binary = false;
                    coverageMask = (1u << (32 - __builtin_clz(coverageMask))) - 1;
                    break;
                }
            }
            // Preserve deferred ordering and the original depth test. With
            // nearest sampling and binary alpha, the colour pass rejects
            // transparent texels and can stamp full coverage in one draw.
            if (binary && g3DepthFunc == GU_LEQUAL && !depthWrite) {
                sceGuDepthMask(GU_TRUE);
                sceGuDrawArray(GU_TRIANGLES, vtype, count, nullptr, submitted);
                sceGuDepthMask(GU_FALSE);
                return;
            }
        }
#endif
        sceGuStencilOp(GU_KEEP, GU_KEEP, GU_KEEP);
        if (!depthWrite)
            sceGuDepthMask(GU_TRUE);
        sceGuDrawArray(GU_TRIANGLES, vtype, count, nullptr, submitted);
        sceGuPixelMask(0x00FFFFFF);
        sceGuDepthMask(GU_TRUE);
        sceGuDepthFunc(GU_LEQUAL);
        sceGuStencilOp(GU_KEEP, GU_KEEP, GU_REPLACE);
        unsigned first = 0, end = 8;
        bool grouped = false, compact = false;
#ifdef PSPOKE_FULLDEX
        if (captureCoverage) {
            ++captureBatches;
#ifdef PSP_NATIVE_DEV
            if (reducedCoverage && captureBatches == 1)
                ++spearReducedFrames;
#endif
            // Modulation can only lower vertex alpha. Skip unreachable
            // stencil thresholds even on textures with varying alpha.
            const unsigned alpha = v[0].color >> 24;
            unsigned peak = alpha;
            bool uniform = !g3TexPartialAlpha;
            for (unsigned i = 1; i < count && (uniform || peak < 208); ++i) {
                unsigned a = v[i].color >> 24;
                if (a > peak)
                    peak = a;
                uniform = uniform && a == alpha;
            }
            if (uniform) {
                end = (alpha + 16) / 32;
                first = end ? end - 1 : 0;
            } else {
                // Only the feedback capture uses coarse coverage. Retain
                // the visibility cutoff and full opacity for bright cores.
                grouped = true;
                compact = reducedCoverage;
                end = compact ? (peak >= 16) + (peak >= 144)
                              : (peak >= 16) + (peak >= 96) + (peak >= 208);
            }
#ifdef PSP_NATIVE_DEV
            ++spearBatches;
            spearPasses += end - first;
#endif
        }
#endif
        // RGB is masked for coverage draws. No destination colour blend is needed.
#ifdef PSPOKE_FULLDEX
        if (captureCoverage && first < end)
            sceGuDisable(GU_BLEND);
#endif
        for (unsigned k = first; k < end; ++k) {
#if defined(PSPOKE_SOULSILVER) && defined(PSPOKE_FULLDEX)
            if (!(coverageMask & (1u << k)))
                continue;
#endif
            static constexpr unsigned thresholds[] = {15, 95, 207};
            static constexpr unsigned coverage[] = {48, 144, 255};
            unsigned ref = grouped ? coverage[k] : (k == 7 ? 255 : (k + 1) * 32);
            unsigned threshold = grouped ? thresholds[k] : k * 32 + 15;
            if (compact) {
                threshold = k ? 143 : 15;
                ref = k ? 255 : 80;
            }
            sceGuAlphaFunc(GU_GREATER, threshold, 0xFF);
            sceGuStencilFunc(GU_GREATER, ref, 0xFF);
            sceGuDrawArray(GU_TRIANGLES, vtype, count, nullptr, submitted);
        }
#ifdef PSPOKE_FULLDEX
        if (captureCoverage && first < end)
            sceGuEnable(GU_BLEND);
#endif
        sceGuPixelMask(0);
        sceGuDepthMask(GU_FALSE);
        sceGuDepthFunc(g3DepthFunc);
        sceGuAlphaFunc(GU_GREATER, 0, 0xff);
        sceGuStencilFunc(GU_ALWAYS, 255, 255);
    }
#ifdef PSP_NATIVE_G3_STATS
    g3DrawUs += sceKernelGetSystemTimeLow() - t0;
    g3DrawN++;
#elif defined(PSP_NATIVE_G3_HWPROF)
    if (drawS) {
        g3DrawUs += sceKernelGetSystemTimeLow() - t0;
        g3DrawN++;
    }
#endif
}
extern "C" void G3SIM_DrawArray() {
    DrawVertices(vertices, (unsigned)(g3ChunkPtr - vertices), true);
}
extern "C" void G3SIM_DrawCleanUp() {
    ResetVertices();
    boundTexture = nullptr;
    rawMatrixGen = 0;
    deferredN = 0;
}
extern "C" void G3SIM_FlushArray() {
    if (g3ChunkPtr != vertices)
        G3SIM_DrawArray();
    ResetVertices();
}

extern "C" void PSPNativeG3Release() {
    for (unsigned i = 0; i < cacheSize; i++) {
        free(cache[i].pixels);
        free(cache[i].snapshot);
    }
    cacheSize = cacheBytes = 0;
    ResetVertices();
}
extern "C" void PSPNativeG3TrimCache() {
    while (cacheSize)
        EvictOne();
}

extern "C" void PSPNativeRawMatrix(const s32 *m, unsigned gen) {
    if (rawMatrixGen == gen && rawMode)
        return;
    G3SIM_FlushArray();
    rawMode = true;
    // The combined clip matrix carries every bone transform. Through-mode
    // draws bypass the GE matrices, so identity persists across those draws.
    if (!rawMatrixGen) {
        ScePspFMatrix4 identity{};
        identity.x.x = identity.y.y = identity.z.z = identity.w.w = 1.0f;
        sceGuEnable(GU_CLIP_PLANES);
        sceGuSetMatrix(GU_VIEW, &identity);
        sceGuSetMatrix(GU_MODEL, &identity);
    }
    rawMatrixGen = gen;
    ScePspFMatrix4 clip;
    float *c = (float *)&clip;
    for (int i = 0; i < 16; i++)
        c[i] = m[i] / 4096.0f;
#ifdef PSPOKE_FULLDEX
    if (battleWide3D)
        for (int i = 0; i < 16; i += 4)
            c[i] *= 256.0f / 384.0f;
#endif
    rawClip = clip;
    sceGuSetMatrix(GU_PROJECTION, &clip);
}

extern "C" void PSPNativeRawMode(int value) {
    if (rawMode != (bool)value) {
        G3SIM_FlushArray();
        rawMode = value;
    }
}
