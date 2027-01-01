// GE-based DS 2D compositor for the native Platinum and SoulSilver builds.
//
// Text backgrounds and tiled sprites are drawn by the PSP GE from 4bpp/8bpp CLUT
// atlases rebuilt from DS VRAM each frame; the GE 3D output buffer is composited
// as a texture (no readback). Per engine, anything not handled (affine/bitmap BGs,
// windows, VRAM display mode) falls back to the software compositor for that frame.
#include "../native-render-opt/native_render.h"
#include "../native-render-opt/native_gpu.h"
#include <nitro.h>
#include "lighting.h"
#include <simulator/g3_handler.h>
#include <simulator/g3_draw.h>
#include <pspkernel.h>
#include <pspgu.h>
#include <pspge.h>
#include <pspdisplay.h>
#include <pspdebug.h>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <malloc.h>
#include <array>
extern "C" void PSPNativeFatal(const char *);
#include "../shared/memlog.h"

static constexpr auto alphaTo5 = []() {
    std::array<u32, 256> a{};
    for (unsigned i = 0; i < 256; i++)
        a[i] = ((i * 31 + 127) / 255) << 24;
    return a;
}();
static unsigned __attribute__((aligned(16))) list[262144];
static unsigned highWater;
// Translucent draws retain pointers into the 3D command list until Present.
// A texture eviction may finish a segment before those draws are submitted.
static unsigned segmentOffset;
extern "C" void *PSPNativeGUGetMemory(unsigned bytes) {
    unsigned used = segmentOffset + sceGuCheckList();
    if (used + bytes + 4096 > sizeof(list)) {
        char b[96];
        snprintf(b, sizeof(b), "GU display list exhausted used=%u request=%u capacity=%u", used, bytes,
                 (unsigned)sizeof(list));
        PSPNativeFatal(b);
    }
    unsigned total = used + bytes;
    if (total > highWater)
        highWater = total;
    return sceGuGetMemory(bytes);
}

static u32 raw[2][256 * 256] __attribute__((aligned(64)));
static GPU2D::Unit engineA(0), engineB(1);
static GPU2D::SoftRenderer renderer;
static bool initialized = false, openFrame = false;
static unsigned frames = 0, lastDraw = 0;
static unsigned inputKeys = 0;
static int mode = 0, down = 0, x = 128, y = 96;
static unsigned bindUs = 0, drawUs = 0, convertUs = 0, displayOffset = 0, lastReadbackUs = 0, last2DUs = 0;
// GE wait profile: time the CPU spends in sceGuSync (hardware-only cost, ~0 under PPSSPP) and mid-frame
// texture fences.
static unsigned geSyncUs = 0, geSync3DUs = 0, geFences = 0;
extern "C" void PSPNativeRenderGeProfile(unsigned *syncUs, unsigned *sync3DUs, unsigned *fences) {
    if (syncUs)
        *syncUs = geSyncUs;
    if (sync3DUs)
        *sync3DUs = geSync3DUs;
    if (fences)
        *fences = geFences;
    geSyncUs = geSync3DUs = geFences = 0;
}
#ifdef OPT_GE_ASYNC
/* OPT_GE_ASYNC: count every sceGuFinish we send; the GE FINISH callback (interrupt) counts
   completions. The k-th callback proves the k-th FINISH executed (lists run in queue order). */
static volatile unsigned geFinishDone = 0;
static unsigned geFinishSent = 0;
static unsigned asSyncErr = 0;
static inline unsigned GuFinishCounted() {
    unsigned size = sceGuFinish();
    geFinishSent++;
    return size;
}
static void AsyncInit();
extern "C" unsigned G3ListPendingFreeHigh();
static inline void GeSyncTimed(unsigned &acc) {
    unsigned t = sceKernelGetSystemTimeLow();
    if (sceGuSync(0, 0) < 0)
        asSyncErr++;
    acc += sceKernelGetSystemTimeLow() - t;
}
#else
static inline unsigned GuFinishCounted() {
    return sceGuFinish();
}
static inline void GeSyncTimed(unsigned &acc) {
    unsigned t = sceKernelGetSystemTimeLow();
    sceGuSync(0, 0);
    acc += sceKernelGetSystemTimeLow() - t;
}
#endif

// On-screen placement of the two DS panels (pixels on the 480x272 display).
// Main panel fills the full height (363x272, ~1.42x nearest-neighbour, no black bars); the touch panel
// (117x88) is centred in the remaining width. The bottom-right corner is left free for the DEV fps counter.
enum { MAIN_X = 0, MAIN_Y = 0, MAIN_W = 363, MAIN_H = 272, SUB_X = 363, SUB_Y = 92, SUB_W = 117, SUB_H = 88 };
/* Display mode from pspoke.cfg next to the EBOOT (written by build.sh --display, editable on the card):
   0 nearest: main panel at 1.42x with nearest sampling, sharp pixels but uneven pixel widths (default);
   1 bilinear: same size, linear sampling, even and smooth but softer;
   2 integer: main panel at exactly 1:1 (256x192) centred in its slot, perfectly crisp, small. */
static int displayMode;
/* layout=single in pspoke.cfg starts in the one-screen layout (issue #18); SELECT+TRIANGLE switches at run
 * time. */
#ifdef PSPOKE_FULLDEX
static int fieldSharpness = 35; // percent nearest sample in the bilinear field pass
#ifdef PSPOKE_SOULSILVER
static bool singleDefault, soulSilverWide;
#else
static bool singleDefault = true;
#endif
#else
static bool singleDefault;
#endif
#ifdef PSPOKE_FULLDEX
static bool pokemonAnimations = true;
extern "C" int FullDexPokemonAnimations(void) {
    return pokemonAnimations;
}
static bool namingActive, firmwareKeyboard, firstKeyboardFrame, softwareKeyboard;
static unsigned keyboardFrames, keyboardGE, keyboardLast, keyboardPeak;
static unsigned long long keyboardElapsed;
#ifdef PSPOKE_SOULSILVER
static void PSPKeyboardTrace(const char *event) {
    PSPNativeMemLog("[KEYBOARD] %s", event);
}
#else
extern "C" void PSPKeyboardTrace(const char *);
#endif
extern "C" int FullDexFirmwareKeyboard() {
    return firmwareKeyboard;
}
extern "C" void FullDexNaming(int active) {
    if (active && !namingActive) {
        keyboardFrames = keyboardGE = keyboardLast = keyboardPeak = 0;
        keyboardElapsed = 0;
    } else if (!active && namingActive && keyboardFrames > 3) {
        PSPNativeMemLog("[KEYBOARD-PERF] frames=%u ge=%u soft=%u avg_frame_us=%u peak_frame_us=%u",
                        keyboardFrames, keyboardGE, keyboardFrames - keyboardGE,
                        (unsigned)(keyboardElapsed / (keyboardFrames - 3)), keyboardPeak);
    }
    firstKeyboardFrame = active && !namingActive;
    namingActive = active != 0;
}
#else
static constexpr bool namingActive = false;
#endif
extern "C" unsigned PSPNativeInputLayoutToggles(void);
#include "../shared/config.h"
static void ReadDisplayConfig() {
    const PSPokeConfig cfg = PSPokeLoadConfig(singleDefault);
    displayMode = cfg.display;
    singleDefault = cfg.single;
#ifdef PSPOKE_SOULSILVER
    soulSilverWide = cfg.wideField;
#endif
#ifdef PSPOKE_FULLDEX
    pokemonAnimations = cfg.animations;
    firmwareKeyboard = cfg.keyboard == 1;
    softwareKeyboard = cfg.keyboard == 2;
    fieldSharpness = cfg.sharpness;
#else
    // Only the FullDex scene adapter supplies a wider field texture.
    if (displayMode == 3)
        displayMode = 0;
    if (displayMode == 4)
        displayMode = 1;
#endif
    printf("[GU2D] display mode %d layout %s\n", displayMode, singleDefault ? "single" : "dual");
}
static bool SingleLayout() {
    return singleDefault ^ ((PSPNativeInputLayoutToggles() & 1) != 0);
}
static unsigned statFallback[2], statGe[2];
extern "C" char PSPNativeOverlayText[128];
char PSPNativeOverlayText[128];
static bool overlayInit = false;
extern "C" void PSPNativeG3Release();
extern "C" void PSPNativeG3TexturesComplete();
extern "C" void G3ListPendingFreeDrain();
extern "C" void PSPNativeGUTextureFence() {
    // Restart the command list without resetting GE registers or clearing buffers.
    // Resume after the completed segment. Rewinding to byte zero here
    // overwrites deferred geometry, including shadows and battle effects.
    if (!openFrame) {
        PSPNativeFatal("GE texture fence outside frame");
    }
    geFences++;
    unsigned finished = GuFinishCounted();
    segmentOffset += (finished + 63u) & ~63u;
    if (segmentOffset + 4096 > sizeof(list))
        PSPNativeFatal("GE texture fence exhausted command list");
#ifdef OPT_GE_ASYNC
    {
        extern unsigned asFenceUs;
        GeSyncTimed(asFenceUs);
    }
#else
    GeSyncTimed(geSyncUs);
#endif
    PSPNativeG3TexturesComplete();
    G3ListPendingFreeDrain();
    // sceGuStart re-emits the SDK default framebuffer, not DrawBufferList's active target.
    unsigned fb = sceGeGetCmd(0x9c) & 0x00ffffffu, fbw = sceGeGetCmd(0x9d) & 0x00ffffffu;
    unsigned format = sceGeGetCmd(0xd2) & 3u;
    fb |= (fbw & 0x00ff0000u) << 8;
    sceGuStart(GU_DIRECT, (u8 *)list + segmentOffset);
    sceGuDrawBufferList(format, (void *)(uintptr_t)fb, fbw & 0xffffu);
}

extern "C" unsigned char PSPNative_GfxRegisters[];
static unsigned reg16(unsigned off) {
    return *(volatile u16 *)(PSPNative_GfxRegisters + off);
}
static unsigned reg32(unsigned off) {
    return *(volatile u32 *)(PSPNative_GfxRegisters + off);
}

// VRAM layout (byte offsets into EDRAM): 0/0x88000 display, 0x110000 3D colour, 0x140000 3D depth
static const u32 VRAM_3D = 0x110000;
// During battle the colour target also uses the old depth allocation.
// Depth then shares the HUD allocation, which is only used after 3D sync.
static int sceneStride = 256;
bool fieldWide3D;
int sceneWidth = 256; // visible columns, independent of the aligned EDRAM stride
#ifdef PSPOKE_FULLDEX
bool battleWide3D;
static bool BattleSpriteScene();
#include "weather-sprites.h"
#ifdef PSPOKE_SOULSILVER
static bool keepPausedField;
#else
static constexpr bool keepPausedField = false;
#endif
static WeatherSprites::Registry weatherSprites;
static WeatherSprites::Background weatherBackground;
extern "C" void FullDexWeatherBackgroundBegin(const void *effect, unsigned resource) {
    weatherBackground.begin(effect, resource);
}
extern "C" void FullDexWeatherBackgroundEnd(const void *effect) {
    weatherBackground.end(effect);
}
extern "C" void FullDexWeatherBackgroundClear() {
    weatherBackground.clear();
}
extern "C" void FullDexWeatherSprites(int active) {
    weatherSprites.recording = active != 0;
}
extern "C" void FullDexWeatherAnchor(int x) {
    weatherSprites.anchor = x;
}
extern "C" void FullDexWeatherObject(unsigned index) {
    weatherSprites.mark(index);
}
extern "C" void FullDexWeatherTransfer() {
    weatherSprites.publish();
}
extern "C" void FullDexWeatherClear() {
    weatherSprites.clear();
}
#endif
static constexpr u32 VRAM_ENGINE[2] = {0x158000, 0x188000}; // 256x192x4 each, stride 256

extern "C" void PSPNativeVramDirty(const void *, u32)
    __attribute__((weak)); // texture-cache write tracking (Platinum)
static void bindRegisters(GPU2D::Unit &u, unsigned base) {
    u.Write32(0, reg32(base));
    for (unsigned off = 8; off <= 0x54; off += 2) {
        if (off == 0x28 || off == 0x2c || off == 0x38 || off == 0x3c) {
            u.Write32(off, reg32(base + off));
            off += 2;
        } else
            u.Write16(off, reg16(base + off));
    }
    u.Write16(0x6c, reg16(base + 0x6c));
}
static void mapMemory(unsigned mainDisplay, bool drawSub) {
    memcpy(GPU::Palette, s_HW_BG_PLTT, 512);
    memcpy(GPU::Palette + 512, s_HW_OBJ_PLTT, 512);
    memcpy(GPU::OAM, s_HW_OAM, 1024);
    if (drawSub) {
        memcpy(GPU::Palette + 1024, s_HW_DB_BG_PLTT, 512);
        memcpy(GPU::Palette + 1536, s_HW_DB_OBJ_PLTT, 512);
        memcpy(GPU::OAM + 1024, s_HW_DB_OAM, 1024);
    }
    GPU::VRAMMap_LCDC = 0;
    for (unsigned i = 0; i < 4; i++) {
        GPU::VRAM[i] = s_HW_LCDC_VRAM + i * 0x20000;
        if ((*(volatile u8 *)(PSPNative_GfxRegisters + 0x240 + i) & 0x87) == 0x80)
            GPU::VRAMMap_LCDC |= 1u << i;
    }
    // Extended palettes are only sampled with DISPCNT bits 30/31.
    // Rebuild on every enabled frame so bank switches need no invalidation.
    const unsigned bg = 0x40000000u, obj = 0x80000000u;
    const unsigned subDisplay = drawSub ? reg32(0x1000) : 0;
    if (!((mainDisplay | subDisplay) & (bg | obj)))
        return;
    if (mainDisplay & bg)
        memset(GPU::VRAMFlat_ABGExtPal, 0, 32768);
    if (mainDisplay & obj)
        memset(GPU::VRAMFlat_AOBJExtPal, 0, 8192);
    if (subDisplay & bg)
        memset(GPU::VRAMFlat_BBGExtPal, 0, 32768);
    if (subDisplay & obj)
        memset(GPU::VRAMFlat_BOBJExtPal, 0, 8192);
    unsigned e = *(volatile u8 *)(PSPNative_GfxRegisters + 0x244);
    if ((mainDisplay & bg) && (e & 0x87) == 0x84)
        memcpy(GPU::VRAMFlat_ABGExtPal, s_HW_LCDC_VRAM + 0x80000, 32768);
    for (unsigned i = 0; i < 2; i++) {
        unsigned c = *(volatile u8 *)(PSPNative_GfxRegisters + 0x245 + i);
        const u8 *src = s_HW_LCDC_VRAM + 0x90000 + i * 0x4000;
        if ((mainDisplay & bg) && (c & 0x87) == 0x84)
            memcpy(GPU::VRAMFlat_ABGExtPal + ((c & 8) ? 16384 : 0), src, 16384);
        if ((mainDisplay & obj) && (c & 0x87) == 0x85)
            memcpy(GPU::VRAMFlat_AOBJExtPal, src, 8192);
    }
    if ((subDisplay & bg) && (*(volatile u8 *)(PSPNative_GfxRegisters + 0x248) & 0x87) == 0x82)
        memcpy(GPU::VRAMFlat_BBGExtPal, s_HW_LCDC_VRAM + 0x98000, 32768);
    if ((subDisplay & obj) && (*(volatile u8 *)(PSPNative_GfxRegisters + 0x249) & 0x87) == 0x83)
        memcpy(GPU::VRAMFlat_BOBJExtPal, s_HW_LCDC_VRAM + 0xa0000, 8192);
}
static void FrameStart(GPU2D::Unit &u) {
    u.VBlankEnd();
    u.Win0Active = (u.Win0Coords[2] > u.Win0Coords[3] ? 1 : 0) | (u.Win0Coords[0] > u.Win0Coords[1] ? 2 : 0);
    u.Win1Active = (u.Win1Coords[2] > u.Win1Coords[3] ? 1 : 0) | (u.Win1Coords[0] > u.Win1Coords[1] ? 2 : 0);
}

// ---------------------------------------------------------------- atlases
// A 4bpp atlas holds 1024 8x8 tiles as a 128x512 T4 texture (64 B per row); an 8bpp
// atlas holds 1024 tiles as 128x512 T8 (128 B per row). Tile n sits at (n&15)*8, (n>>4)*8.
struct Atlas {
    u8 *data;
    u32 key;
    u16 stamp[1024];
    bool bpp8;
    u32 gen;
    u32 capacity;
    const u8 *source;
    u32 tilebase, sourceMask;
};
static Atlas bgAtlas[2][4];   // one per BG layer per frame
static Atlas objAtlas4[2][8]; // per engine: OBJ VRAM 256 KB / 32 KB pages of 4bpp tiles
static Atlas objAtlas8[2][4]; // per engine: 64 KB pages of 8bpp tiles
static u32 frameGen = 1;
static void AdvanceAtlasFrame() {
    if ((++frameGen & 0xFFFF) != 0)
        return;
    // A tile may be unused for a full 16-bit generation cycle. Invalidate it
    // before reusing generation 1, rather than accepting its old graphics.
    for (auto &engine : objAtlas4)
        for (auto &a : engine)
            memset(a.stamp, 0, sizeof(a.stamp));
    for (auto &engine : objAtlas8)
        for (auto &a : engine)
            memset(a.stamp, 0, sizeof(a.stamp));
    for (auto &engine : bgAtlas)
        for (auto &a : engine)
            a.gen = 0;
    ++frameGen;
}
extern "C" void PSPNativeG3TrimCache();
static unsigned atlasBytes, atlasCount, atlasHighBytes, atlasAllocCalls, atlasAllocFails;
// Instrumentation + survivable fallback. A missing atlas must never be written
// through: callers get a shared scratch page instead, and the frame renders
// wrong rather than corrupting memory or killing the process.
static u8 atlasFallback[65536] __attribute__((aligned(64)));
extern "C" void PSPNativeRenderMemStats(unsigned *count, unsigned *bytes, unsigned *high, unsigned *calls,
                                        unsigned *fails, unsigned *guHigh, unsigned *guCap) {
    if (count)
        *count = atlasCount;
    if (bytes)
        *bytes = atlasBytes;
    if (high)
        *high = atlasHighBytes;
    if (calls)
        *calls = atlasAllocCalls;
    if (fails)
        *fails = atlasAllocFails;
    if (guHigh)
        *guHigh = highWater;
    if (guCap)
        *guCap = (unsigned)sizeof(list);
}
static inline bool AtlasIsFallback(const u8 *d) {
    return d == atlasFallback;
}
static u8 *AtlasData(Atlas &a, unsigned bytes = 65536) {
    if (a.data) {
        if (a.capacity != bytes) {
            PSPNativeFatal("atlas capacity mismatch");
        }
        return a.data;
    }
    atlasAllocCalls++;
    a.data = (u8 *)memalign(64, bytes);
    if (!a.data) {
        PSPNativeG3TrimCache();
        a.data = (u8 *)memalign(64, bytes);
    }
    if (!a.data) {
        atlasAllocFails++;
        // Loud, but rate limited: this can otherwise fire for every atlas every frame
        // and the printf storm would itself look like a hang.
        if (atlasAllocFails <= 8 || atlasAllocFails % 600 == 0)
            printf("[ATLAS] allocation FAILED bytes=%u live=%u count=%u maxfree=%u totalfree=%u fails=%u\n",
                   bytes, atlasBytes, atlasCount, (unsigned)sceKernelMaxFreeMemSize(),
                   (unsigned)sceKernelTotalFreeMemSize(), atlasAllocFails);
        // Do not abort and do not return NULL: hand back a zeroed scratch page that is
        // always at least as large as any atlas we allocate (64 KiB).
        memset(atlasFallback, 0, bytes < sizeof(atlasFallback) ? bytes : sizeof(atlasFallback));
        return atlasFallback;
    }
    a.capacity = bytes;
    atlasBytes += bytes;
    atlasCount++;
    if (atlasBytes > atlasHighBytes)
        atlasHighBytes = atlasBytes;
    memset(a.data, 0, bytes);
    return a.data;
}
static void ReleaseAtlases() {
    for (auto &engine : bgAtlas)
        for (auto &a : engine) {
            free(a.data);
            a = {};
        }
    for (auto &engine : objAtlas4)
        for (auto &a : engine) {
            free(a.data);
            a = {};
        }
    for (auto &engine : objAtlas8)
        for (auto &a : engine) {
            free(a.data);
            a = {};
        }
    atlasBytes = 0;
    atlasCount = 0;
}

static inline void ConvertTile4(u8 *atlas, u32 n, const u8 *src) {
    u8 *d = atlas + ((n >> 4) * 8 * 64) + ((n & 15) * 4);
    for (int r = 0; r < 8; r++)
        *(u32 *)(d + r * 64) = *(const u32 *)(src + r * 4);
}
static inline void ConvertTile8(u8 *atlas, u32 n, const u8 *src) {
    u8 *d = atlas + ((n >> 4) * 8 * 128) + ((n & 15) * 8);
    for (int r = 0; r < 8; r++) {
        *(u32 *)(d + r * 128) = *(const u32 *)(src + r * 8);
        *(u32 *)(d + r * 128 + 4) = *(const u32 *)(src + r * 8 + 4);
    }
}
// whole-charset conversion for a BG (1024 tiles from tilesetaddr, wrapping in VRAM)
static u8 *BuildBGAtlas(int engine, int slot, const u8 *vram, u32 mask, u32 tilesetaddr, bool bpp8) {
    Atlas *slots = bgAtlas[engine];
    Atlas &a = slots[slot];
    auto matches = [&](const Atlas &v) {
        return v.data && v.gen == frameGen && v.source == vram && v.tilebase == tilesetaddr &&
               v.sourceMask == mask && v.bpp8 == bpp8;
    };
    if (matches(a))
        return a.data;
    for (int s = 0; s < slot; s++)
        if (matches(slots[s]))
            return slots[s].data;
    u8 *d = AtlasData(a);
    // Out of memory: draw from a blank page this frame and retry the allocation next frame.
    if (AtlasIsFallback(d)) {
        a.gen = 0;
        return d;
    }
    a.gen = frameGen;
    a.source = vram;
    a.tilebase = tilesetaddr;
    a.sourceMask = mask;
    a.bpp8 = bpp8;
    if (bpp8) {
        for (u32 n = 0; n < 1024; n++)
            ConvertTile8(d, n, vram + ((tilesetaddr + n * 64) & mask));
    } else {
        for (u32 n = 0; n < 1024; n++)
            ConvertTile4(d, n, vram + ((tilesetaddr + n * 32) & mask));
    }
    sceKernelDcacheWritebackRange(d, 65536);
    return d;
}
// During the leader intro the portrait and VS cells occupy consecutive
// tiles. Publish each touched range before submitting its sprite.
struct ObjWrites {
    u8 *base;
    unsigned first, end;
    void publish() {
        if (base)
            sceKernelDcacheWritebackRange(base + first, end - first);
        base = nullptr;
        end = 0;
    }
    void add(u8 *d, unsigned offset, unsigned size) {
        if (base != d && base)
            publish();
        if (!base || offset < first)
            first = offset;
        if (offset + size > end)
            end = offset + size;
        base = d;
    }
};
static ObjWrites *leaderWrites;
static unsigned leaderPieces;
static bool hmCellPass;
static inline void PublishObj(u8 *d, unsigned row, unsigned size) {
    if (leaderWrites)
        leaderWrites->add(d, row * size, size);
    else
        sceKernelDcacheWritebackRange(d + row * size, size);
}
// lazy per-tile OBJ conversion; returns atlas data, converting the tile if stale
static u8 *ObjTile(int e, u32 byteaddr, bool bpp8, const u8 *vram, u32 mask, u32 *tileOut) {
    if (bpp8) {
        Atlas &a = objAtlas8[e][(byteaddr >> 16) & 3];
        u8 *d = AtlasData(a);
        u32 n = (byteaddr >> 6) & 1023;
        *tileOut = n;
        if (AtlasIsFallback(d))
            return d; // no atlas this frame: blank tile, stamp left stale so it converts later
        if (a.stamp[n] != (u16)frameGen) {
            a.stamp[n] = (u16)frameGen;
            ConvertTile8(d, n, vram + (byteaddr & mask & ~63u));
            PublishObj(d, n >> 4, 1024);
        }
        return d;
    }
    Atlas &a = objAtlas4[e][(byteaddr >> 15) & 7];
    u8 *d = AtlasData(a, 32768);
    u32 n = (byteaddr >> 5) & 1023;
    *tileOut = n;
    if (AtlasIsFallback(d))
        return d;
    if (a.stamp[n] != (u16)frameGen) {
        a.stamp[n] = (u16)frameGen;
        ConvertTile4(d, n, vram + (byteaddr & mask & ~31u));
        PublishObj(d, n >> 4, 512);
    }
    return d;
}

// ---------------------------------------------------------------- CLUTs
static u16 __attribute__((aligned(16))) clutBG4[2][256], clutBG8[2][256], clutOBJ4[2][256], clutOBJ8[2][256],
    clutExt[256];
static void BuildClut(u16 *dst, const u16 *pal, bool banks) {
    for (int i = 0; i < 256; i++) {
        u16 c = pal[i] & 0x7FFF;
        bool opaque = banks ? ((i & 15) != 0) : (i != 0);
        dst[i] = opaque ? (c | 0x8000) : 0;
    }
    sceKernelDcacheWritebackRange(dst, 512);
}
static const u16 *curClut = nullptr;
static int curClutMask = -1, curBank = -1;
static void UseClut(const u16 *clut, int mask, int bank) {
    if (curClut != clut || clut == clutExt) {
        const u16 *source = clut;
        if (clut == clutExt) {
            u16 *snapshot = (u16 *)(((uintptr_t)PSPNativeGUGetMemory(512 + 15) + 15) & ~(uintptr_t)15);
            memcpy(snapshot, clut, 512);
            sceKernelDcacheWritebackRange(snapshot, 512);
            source = snapshot;
        }
        sceGuClutLoad(16, source);
        curClut = clut;
        curClutMask = -1;
    }
    if (curClutMask != mask || curBank != bank) {
        sceGuClutMode(GU_PSM_5551, 0, mask, bank);
        curClutMask = mask;
        curBank = bank;
    }
}
static const void *curTex = nullptr;
static int curTexFmt = -1;
static void UseTexture(const void *tex, int fmt) {
    if (curTexFmt != fmt) {
        sceGuTexMode(fmt, 0, 0, 0);
        curTexFmt = fmt;
    }
    if (curTex != tex) {
        sceGuTexImage(0, 128, 512, 128, tex);
        curTex = tex;
    }
}

// ---------------------------------------------------------------- vertex batches
struct V {
    s16 u, v, x, y, z;
};
struct Batch {
    V *v;
    u32 n;
};
static inline void Quad(Batch &b, int x0, int y0, int u0, int v0, int u1, int v1) {
    V *p = b.v + b.n * 2;
    p[0] = {(s16)u0, (s16)v0, (s16)x0, (s16)y0, 0};
    p[1] = {(s16)u1, (s16)v1, (s16)(x0 + 8), (s16)(y0 + 8), 0};
    b.n++;
}
static inline void Flush(Batch &b) {
    if (b.n) {
        sceGuDrawArray(GU_SPRITES, GU_TEXTURE_16BIT | GU_VERTEX_16BIT | GU_TRANSFORM_2D, b.n * 2, 0, b.v);
        b.n = 0;
    }
}

// ---------------------------------------------------------------- feature check
static bool IsTextBG(u32 dispcnt, int bg) {
    u32 m = dispcnt & 7;
    if (bg < 2)
        return true; // BG0/BG1 are always text (BG0 may be 3D, handled separately)
    if (bg == 2)
        return m == 0 || m == 1 || m == 3;
    return m == 0; // BG3
}
static bool IsAffineTiled(u32 d, int bg) {
    if (bg < 2)
        return false;
    unsigned m = d & 7;
    return bg == 2 ? (m == 2 || m == 4 || m == 5) : (m >= 1 && m <= 5);
}
#ifdef PSPOKE_FULLDEX
// The Pokédex dial uses a non-wrapping 256x256 indexed map on sub BG3.
static bool RotatingMap(const GPU2D::Unit &u, int bg) {
    if (!u.Num || bg != 3 || (u.DispCnt & 7) != 1 || (u.BGCnt[3] & 0xe040) != 0x4000)
        return false;
    int a = u.BGRotA[1], b = u.BGRotB[1], c = u.BGRotC[1], d = u.BGRotD[1];
    if (!b && !c && a > 0 && d > 0)
        return false;
    if (a < -512 || a > 512 || b < -512 || b > 512 || c < -512 || c > 512 || d < -512 || d > 512)
        return false;
    return a * d - b * c >= 32768;
}
// The trade tube uses a wrapping 1024-pixel affine map and an
// extended-palette shimmer layer. Keep both on the GE with the 3D ball.
static bool TradeMap(const GPU2D::Unit &u, int bg) {
    if ((u.DispCnt & 7) != 4 || bg < 2 || (u.BGCnt[bg] & 0x40))
        return false;
    int i = bg - 2;
    if (u.BGRotB[i] || u.BGRotC[i])
        return false;
    if ((u.BGCnt[2] & 0xff3c) != 0xf600 || (u.BGCnt[3] & 0xffbc) != 0x7e10)
        return false;
    return bg == 2 || (u.BGRotA[i] == 256 && u.BGRotD[i] == 256);
}
#endif
#ifdef PSPOKE_SOULSILVER
#include "../soulsilver-native-assets/renderer/transition.h"
static SSTransition ssTransition;
#endif
static bool AffineSupported(const GPU2D::Unit &u, int bg) {
#ifdef PSPOKE_FULLDEX
#ifdef PSPOKE_SOULSILVER
    if (!u.Num && bg == 3 && ssTransition.visible)
        return true;
#endif
    if (TradeMap(u, bg))
        return true;
#endif
    if (!IsAffineTiled(u.DispCnt, bg) || (u.BGCnt[bg] >> 14) > 1)
        return false;
    bool extended = (bg == 2) ? ((u.DispCnt & 7) == 5) : ((u.DispCnt & 7) >= 3);
    if (extended && ((u.BGCnt[bg] & 0x80) || (u.DispCnt & 0x40000000)))
        return false;
#ifdef PSPOKE_FULLDEX
    if (RotatingMap(u, bg))
        return true;
#endif
    int i = bg - 2;
    return !(u.BGCnt[bg] & 0x2040) && u.BGRotB[i] == 0 && u.BGRotC[i] == 0 && u.BGRotA[i] > 0 &&
           u.BGRotD[i] > 0;
}
#ifdef PSPOKE_SOULSILVER
#include "../soulsilver-native-assets/renderer/native_window_rows.h"
extern "C" int SSNativeCaptureWindowRows(SSNativeWindowRow rows[2][192]);
static SSNativeWindowRow windowRows[2][192];
// The bottom menu can animate its window while the battlefield has none.
static unsigned rowWindows;
#else
static constexpr unsigned rowWindows = 0;
#endif
static bool HasRowWindows(const GPU2D::Unit &u) {
    return (rowWindows & (1u << u.Num)) != 0;
}
static bool EngineSupported(const GPU2D::Unit &u, bool vramCapture = false) {
    u32 d = u.DispCnt;
    if (!vramCapture && ((d >> 16) & 3) != 1)
        return false; // only normal graphics display mode
    // A DS window ending at X=0 wraps exactly at the right edge. The
    // battle panel slides in this way and fits a single GE stencil rect.
    for (int w = 0; !HasRowWindows(u) && w < 2; ++w)
        if (d & (0x2000u << w)) {
            const auto *c = w ? u.Win1Coords : u.Win0Coords;
            if ((c[0] > c[1] && c[1] != 0) || c[2] > c[3])
                return false;
        }
    if ((d & 7) == 6)
        return false; // large bitmap mode
    for (int bg = 0; bg < 4; bg++)
        if ((d & (0x100u << bg)) && !IsTextBG(d, bg) && !AffineSupported(u, bg))
            return false;
    if (u.BGMosaicSize[0] | u.BGMosaicSize[1]) {
    } // mosaic ignored (approximation)
    return true;
}

// ---------------------------------------------------------------- drawing
static void SetBlendAlpha(bool on, unsigned eva, unsigned evb) {
    if (!on) {
        sceGuDisable(GU_BLEND);
        return;
    }
    u32 fa = Lighting::coefficient(eva), fb = Lighting::coefficient(evb);
    sceGuEnable(GU_BLEND);
    sceGuBlendFunc(GU_ADD, GU_FIX, GU_FIX, fa | (fa << 8) | (fa << 16), fb | (fb << 8) | (fb << 16));
}
static void DrawTextBG(GPU2D::Unit &u, int bg, bool blend, unsigned pageX = 0, int width = 256) {
    u32 d = u.DispCnt;
    u16 bgcnt = u.BGCnt[bg];
    const u8 *vram;
    u32 mask;
    u.GetBGVRAM(*(u8 **)&vram, mask);
    u32 tileset, tilemap;
    const u16 *pal;
    if (u.Num) {
        tileset = (bgcnt & 0x3C) << 12;
        tilemap = (bgcnt & 0x1F00) << 3;
        pal = (const u16 *)&GPU::Palette[0x400];
    } else {
        tileset = ((d & 0x07000000) >> 8) + ((bgcnt & 0x3C) << 12);
        tilemap = ((d & 0x38000000) >> 11) + ((bgcnt & 0x1F00) << 3);
        pal = (const u16 *)&GPU::Palette[0];
    }
    bool bpp8 = (bgcnt & 0x80) != 0, wide = (bgcnt & 0x4000) != 0, tall = (bgcnt & 0x8000) != 0;
    bool extpal = bpp8 && (d & 0x40000000);
    u32 extslot = ((bg < 2) && (bgcnt & 0x2000)) ? (2 + bg) : bg;
    u32 xoff = (u.BGXPos[bg] + pageX) & 0x1FF, yoff = u.BGYPos[bg] & 0x1FF;
    if (blend && u.EVA == 0 && u.EVB >= 16)
        return;
    // Text backgrounds only sample the visible 33x25 tile window. Keep this page
    // private to the layer: an affine layer may need tiles outside that window.
    Atlas &storage = bgAtlas[u.Num][bg];
    storage.gen = 0;
    u8 *atlas = AtlasData(storage);
    if (AtlasIsFallback(atlas))
        return;
    struct Cell {
        u16 entry;
        u8 x, y;
    };
    Cell cells[49 * 25]; // Up to 384 field pixels plus seven scroll pixels
    unsigned count = 0, groupTiles[16] = {};
    // A tile can change in VRAM between frames. Check transparency once per
    // referenced tile per draw, including tile 0 (which can contain artwork).
    u8 state[1024] = {}; // 0 unseen, 1 transparent, 2 converted
    const int cols = (width + (xoff & 7) + 7) / 8, rows = 24 + ((yoff & 7) != 0);
    for (int ty = 0; ty < rows; ty++) {
        unsigned my = (yoff >> 3) + ty;
        u32 row = tilemap + ((my & 31) << 6);
        if (tall && (my & 32))
            row += wide ? 0x1000 : 0x800;
        for (int tx = 0; tx < cols; tx++) {
            unsigned mx = (xoff >> 3) + tx;
            u32 off = row + ((mx & 31) << 1) + (wide && (mx & 32) ? 0x800 : 0);
            u16 e = *(const u16 *)&vram[off & mask];
            unsigned tile = e & 1023;
            if (!state[tile]) {
                unsigned bytes = bpp8 ? 64 : 32;
                const u8 *src = vram + ((tileset + tile * bytes) & mask);
                const u32 *words = (const u32 *)src;
                unsigned k = 0;
                while (k < bytes / 4 && !words[k])
                    ++k;
                if (k == bytes / 4) {
                    state[tile] = 1;
                    continue;
                }
                if (bpp8)
                    ConvertTile8(atlas, tile, src);
                else
                    ConvertTile4(atlas, tile, src);
                state[tile] = 2;
            }
            if (state[tile] == 1)
                continue;
            cells[count++] = {e, (u8)tx, (u8)ty};
            groupTiles[bpp8 && !extpal ? 0 : e >> 12]++;
        }
    }
    if (!count)
        return;
    sceKernelDcacheWritebackRange(atlas, bpp8 ? 65536 : 32768);
    UseTexture(atlas, bpp8 ? GU_PSM_T8 : GU_PSM_T4);
    Batch groups[16] = {};
    for (int g = 0; g < 16; g++)
        if (groupTiles[g])
            groups[g].v = (V *)PSPNativeGUGetMemory(sizeof(V) * 2 * groupTiles[g]);
    for (unsigned i = 0; i < count; i++) {
        const Cell &cell = cells[i];
        u16 e = cell.entry;
        int u0 = (e & 15) * 8, v0 = ((e & 1023) >> 4) * 8, u1 = u0 + 8, v1 = v0 + 8;
        if (e & 0x400) {
            int t = u0;
            u0 = u1;
            u1 = t;
        }
        if (e & 0x800) {
            int t = v0;
            v0 = v1;
            v1 = t;
        }
        Quad(groups[bpp8 && !extpal ? 0 : e >> 12], cell.x * 8 - int(xoff & 7), cell.y * 8 - int(yoff & 7),
             u0, v0, u1, v1);
    }
    SetBlendAlpha(blend, u.EVA, u.EVB);
    for (int g = 0; g < 16; g++) {
        if (!groups[g].n)
            continue;
        if (bpp8) {
            if (extpal) {
                BuildClut(clutExt, u.GetBGExtPal(extslot, g), false);
                UseClut(clutExt, 0xFF, 0);
                curClut = nullptr;
            } else
                UseClut(clutBG8[u.Num], 0xFF, 0);
        } else
            UseClut(clutBG4[u.Num], 0x0F, g);
        Flush(groups[g]);
    }
}
// Axis-aligned affine tiled backgrounds. Partition destination pixels by source
// tile, so even a nearly edge-on card needs only visible tile rectangles.
static void DrawAffineBG(GPU2D::Unit &u, int bg, bool blend, bool shimmer = false) {
    u32 d = u.DispCnt;
    u16 cnt = u.BGCnt[bg];
    int i = bg - 2;
    const u8 *vram;
    u32 mask;
    u.GetBGVRAM(*(u8 **)&vram, mask);
    u32 base = (cnt & 0x3C) << 12, map = (cnt & 0x1F00) << 3;
    if (!u.Num) {
        base += (d & 0x07000000) >> 8;
        map += (d & 0x38000000) >> 11;
    }
    bool ext = (bg == 2) ? ((d & 7) == 5) : ((d & 7) >= 3), ep = ext && (d & 0x40000000);
    int size = 128 << (cnt >> 14), a = u.BGRotA[i], dd = u.BGRotD[i];
    int rx = u.BGXRef[i], ry = u.BGYRef[i];
    bool identity = a == 256 && dd == 256;
#ifdef PSPOKE_FULLDEX
    if (RotatingMap(u, bg)) {
        // Reassemble the map only when its indices or character tiles change.
        // The palette can change independently. The GE handles rotation and clipping.
        static u8 image[256 * 256] __attribute__((aligned(64)));
        static u8 tiles[256 * 64], indices[32 * 32];
        static bool valid = false;
        const u8 *chars = vram + (base & mask), *mapData = vram + (map & mask);
        if (!valid || memcmp(indices, mapData, sizeof indices) || memcmp(tiles, chars, sizeof tiles)) {
            memcpy(indices, mapData, sizeof indices);
            memcpy(tiles, chars, sizeof tiles);
            for (int n = 0; n < 1024; ++n) {
                u8 *dst = image + (n >> 5) * 2048 + (n & 31) * 8;
                const u8 *src = tiles + indices[n] * 64;
                for (int y = 0; y < 8; ++y)
                    memcpy(dst + 256 * y, src + 8 * y, 8);
            }
            sceKernelDcacheWritebackRange(image, sizeof image);
            valid = true;
        }
        const int b = u.BGRotB[i], c = u.BGRotC[i];
        const float inv = 1.0f / (a * dd - b * c);
        struct Point {
            float u, v, x, y, z;
        };
        auto *p = (Point *)PSPNativeGUGetMemory(sizeof(Point) * 4);
        for (int j = 0; j < 4; ++j) {
            int x = (j & 1) * 256, y = (j >> 1) * 256;
            float dx = x * 256.0f - rx, dy = y * 256.0f - ry;
            p[j] = {(float)x, (float)y, (dd * dx - b * dy) * inv + 0.5f, (a * dy - c * dx) * inv + 0.5f, 0};
        }
        SetBlendAlpha(blend, u.EVA, u.EVB);
        UseClut(clutBG8[u.Num], 255, 0);
        sceGuTexMode(GU_PSM_T8, 0, 0, 0);
        sceGuTexImage(0, 256, 256, 256, image);
        sceGuTexFlush();
        curTex = nullptr;
        curTexFmt = -1;
        sceGuDrawArray(GU_TRIANGLE_STRIP, GU_TEXTURE_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_2D, 4, 0, p);
        return;
    }
#endif
    const bool wrap = (cnt & 0x2000) != 0;
    if (!identity || (wrap && !ext)) {
        // Exact DS nearest-neighbor source sampling. GE sprite/triangle fast paths
        // disagree at some fractional UV boundaries; upload indices, not RGBA.
        Atlas &storage = bgAtlas[u.Num][bg];
        u8 *pixels = AtlasData(storage);
        storage.gen = 0;
        // atlasFallback is 65536 bytes, larger than the 256*192 this path writes.
        if (wrap && !ext) {
            // The trade tube scrolls vertically at 1:1 for most of the sequence.
            // Fetch one map entry per eight pixels and copy whole tile rows.
            const unsigned sx0 = (rx >> 8) & (size - 1);
            const bool aligned = a == 256 && !(sx0 & 7);
            unsigned tileX[256], texelX[256];
            if (!aligned)
                for (int x = 0; x < 256; x++) {
                    unsigned sx = ((rx + x * a) >> 8) & (size - 1);
                    tileX[x] = sx >> 3;
                    texelX[x] = sx & 7;
                }
            int previous = -1;
            for (int y = 0; y < 192; y++) {
                int sy = ((ry + y * dd) >> 8) & (size - 1);
                u8 *row = pixels + y * 256;
                if (sy == previous) {
                    memcpy(row, row - 256, 256);
                    continue;
                }
                previous = sy;
                unsigned start = map + (sy >> 3) * (size / 8), chars = base + (sy & 7) * 8;
                if (aligned) {
                    for (unsigned x = 0; x < 256; x += 8) {
                        unsigned tile = vram[(start + (((sx0 + x) & (size - 1)) >> 3)) & mask];
                        memcpy(row + x, vram + ((chars + tile * 64) & mask), 8);
                    }
                } else
                    for (int x = 0; x < 256; x++) {
                        unsigned tile = vram[(start + tileX[x]) & mask];
                        row[x] = vram[(chars + tile * 64 + texelX[x]) & mask];
                    }
            }
        } else
            for (int y = 0; y < 192; y++) {
                int qy = ry + y * dd;
                u8 *row = pixels + y * 256;
                if (qy < 0 || qy >= size * 256) {
                    memset(row, 0, 256);
                    continue;
                }
                unsigned maprow = (qy >> 11) * (size / 8);
                int py = (qy >> 8) & 7;
                for (int x = 0, qx = rx; x < 256; x++, qx += a) {
                    if (qx < 0 || qx >= size * 256) {
                        row[x] = 0;
                        continue;
                    }
                    unsigned off = maprow + (qx >> 11);
                    u16 e = ext ? *(const u16 *)&vram[(map + off * 2) & mask] : vram[(map + off) & mask];
                    int px = (qx >> 8) & 7, yy = py;
                    if (ext && (e & 0x400))
                        px = 7 - px;
                    if (ext && (e & 0x800))
                        yy = 7 - yy;
                    row[x] = vram[(base + (ext ? (e & 1023) : e) * 64 + yy * 8 + px) & mask];
                }
            }
        sceKernelDcacheWritebackRange(pixels, 256 * 192);
        if (blend && u.EVA == 0 && u.EVB >= 16)
            return;
        SetBlendAlpha(blend, u.EVA, u.EVB);
        UseClut(clutBG8[u.Num], 255, 0);
        sceGuTexMode(GU_PSM_T8, 0, 0, 0);
        sceGuTexImage(0, 256, 256, 256, pixels);
        sceGuTexFlush();
        curTex = nullptr;
        curTexFmt = -1;
        V *v = (V *)PSPNativeGUGetMemory(2 * sizeof(V));
        v[0] = {0, 0, 0, 0, 0};
        v[1] = {256, 192, 256, 192, 0};
        sceGuDrawArray(GU_SPRITES, GU_TEXTURE_16BIT | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 2, 0, v);
        return;
    }

    struct Run {
        int begin, end, tile;
    };
    Run xr[256], yr[192];
    int nx = 0, ny = 0;
    for (int x = 0; x < 256;) {
        int q = rx + x * a;
        if (!wrap && (q < 0 || q >= size * 256)) {
            x++;
            continue;
        }
        int t = q >> 11, e = x + 1;
        while (e < 256 && ((rx + e * a) >> 11) == t)
            e++;
        xr[nx++] = {x, e, t};
        x = e;
    }
    for (int y = 0; y < 192;) {
        int q = ry + y * dd;
        if (!wrap && (q < 0 || q >= size * 256)) {
            y++;
            continue;
        }
        int t = q >> 11, e = y + 1;
        while (e < 192 && ((ry + e * dd) >> 11) == t)
            e++;
        yr[ny++] = {y, e, t};
        y = e;
    }
    if (!nx || !ny)
        return;
    u8 *atlas = BuildBGAtlas(u.Num, bg, vram, mask, base, true);
    UseTexture(atlas, GU_PSM_T8);
    if (blend && u.EVA == 0 && u.EVB >= 16)
        return;
    if (shimmer)
        SetBlendAlpha(true, u.EVB, 16);
    else
        SetBlendAlpha(blend, u.EVA, u.EVB);
    unsigned counts[16] = {};
    for (int y = 0; y < ny; y++)
        for (int x = 0; x < nx; x++) {
            unsigned off = (yr[y].tile & (size / 8 - 1)) * (size / 8) + (xr[x].tile & (size / 8 - 1));
            u16 e = ext ? *(const u16 *)&vram[(map + off * 2) & mask] : vram[(map + off) & mask];
            counts[ep ? e >> 12 : 0]++;
        }
    V *verts[16];
    unsigned used[16] = {};
    for (int g = 0; g < 16; g++)
        verts[g] = counts[g] ? (V *)PSPNativeGUGetMemory(counts[g] * 2 * sizeof(V)) : nullptr;
    for (int y = 0; y < ny; y++)
        for (int x = 0; x < nx; x++) {
            Run xx = xr[x], yy = yr[y];
            unsigned off = (yy.tile & (size / 8 - 1)) * (size / 8) + (xx.tile & (size / 8 - 1));
            u16 e = ext ? *(const u16 *)&vram[(map + off * 2) & mask] : vram[(map + off) & mask];
            unsigned tile = ext ? (e & 1023) : e, g = ep ? e >> 12 : 0;
            int x0 = ((rx + xx.begin * a) >> 8) - xx.tile * 8, y0 = ((ry + yy.begin * dd) >> 8) - yy.tile * 8;
            int x1 = x0 + xx.end - xx.begin, y1 = y0 + yy.end - yy.begin;
            if (ext && (e & 0x400)) {
                x0 = 8 - x0;
                x1 = 8 - x1;
            }
            if (ext && (e & 0x800)) {
                y0 = 8 - y0;
                y1 = 8 - y1;
            }
            int tu = (tile & 15) * 8, tv = (tile >> 4) * 8;
            V *v = verts[g] + 2 * used[g]++;
            v[0] = {(s16)(tu + x0), (s16)(tv + y0), (s16)xx.begin, (s16)yy.begin, 0};
            v[1] = {(s16)(tu + x1), (s16)(tv + y1), (s16)xx.end, (s16)yy.end, 0};
        }
    for (int g = 0; g < 16; g++) {
        if (!used[g])
            continue;
        if (ep) {
            BuildClut(clutExt, u.GetBGExtPal(bg, g), false);
            UseClut(clutExt, 255, 0);
            curClut = nullptr;
        } else
            UseClut(clutBG8[u.Num], 255, 0);
        sceGuDrawArray(GU_SPRITES, GU_TEXTURE_16BIT | GU_VERTEX_16BIT | GU_TRANSFORM_2D, used[g] * 2, 0,
                       verts[g]);
    }
}
static void Draw3DLayer(bool blend, int origin = 0, int width = 256) {
    const int start = fieldWide3D ? 0 : (sceneStride - 256) / 2 + origin;
    const int end = fieldWide3D ? sceneWidth : start + width;
    sceGuTexMode(GU_PSM_8888, 0, 0, 0);
    curTexFmt = GU_PSM_8888;
    sceGuTexImage(0, sceneStride == 256 ? 256 : 512, 256, sceneStride, (u8 *)sceGeEdramGetAddr() + VRAM_3D);
    curTex = nullptr;
    /* 3D colour is premultiplied by coverage (see g3_backend.cpp DrawVertices): src*1 + dst*(1-a). */
    sceGuEnable(GU_BLEND);
    sceGuBlendFunc(GU_ADD, GU_FIX, GU_ONE_MINUS_SRC_ALPHA, 0xFFFFFF, 0);
    V *v = (V *)PSPNativeGUGetMemory(2 * sizeof(V));
    v[0] = {(s16)start, 0, 0, 0, 0};
    v[1] = {(s16)end, 192, (s16)width, 192, 0};
    sceGuDrawArray(GU_SPRITES, GU_TEXTURE_16BIT | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 2, 0, v);
    sceGuDisable(GU_BLEND);
    curTexFmt = -1;
    (void)blend;
}
static const s32 spritewidth[16] = {8, 16, 8, 8, 16, 32, 8, 8, 32, 32, 16, 8, 64, 64, 32, 8};
static const s32 spriteheight[16] = {8, 8, 16, 8, 16, 8, 32, 8, 32, 16, 32, 8, 64, 32, 64, 8};
// affine tile: 2 triangles (6 vertices); inv = inverse affine matrix (float), centre = box centre on screen
struct TBatch {
    V *v;
    u32 n;
};
static inline void FlushT(TBatch &b) {
    if (b.n) {
        sceGuDrawArray(GU_TRIANGLES, GU_TEXTURE_16BIT | GU_VERTEX_16BIT | GU_TRANSFORM_2D, b.n * 6, 0, b.v);
        b.n = 0;
    }
}
static inline void TileAffine(TBatch &b, float cx, float cy, float tcx, float tcy, const float *inv, int tx0,
                              int ty0, int u0, int v0) {
    // texture-space corners of the tile relative to the texture centre -> screen corners
    float px[4], py[4];
    const int dx[4] = {0, 8, 8, 0}, dy[4] = {0, 0, 8, 8};
    for (int i = 0; i < 4; i++) {
        float ex = (tx0 + dx[i]) - tcx, ey = (ty0 + dy[i]) - tcy;
        px[i] = cx + inv[0] * ex + inv[1] * ey;
        py[i] = cy + inv[2] * ex + inv[3] * ey;
    }
    const int uu[4] = {u0, u0 + 8, u0 + 8, u0}, vv[4] = {v0, v0, v0 + 8, v0 + 8};
    const int order[6] = {0, 1, 2, 0, 2, 3};
    V *p = b.v + b.n * 6;
    for (int i = 0; i < 6; i++) {
        int k = order[i];
        p[i] = {(s16)uu[k], (s16)vv[k], (s16)(px[k] + 0.5f), (s16)(py[k] + 0.5f), 0};
    }
    b.n++;
}
#include "obj-page.h"
// Keep a single immutable image for the centre and both battle margins.
// The GE consumes these list allocations before the list is reused.
static const u8 *packedObj[128];
#ifdef PSPOKE_FULLDEX
// The spinning trainer ball uses two copies of four 64x64 pieces.
// At the split it changes to two pairs, top first. Match the whole
// cell layout, not individual large sprites in unrelated scenes.
static int ballFirst = -1, ballPieces;
static void FindTrainerBall(const u16 *oam, bool split) {
    ballFirst = -1;
    ballPieces = 0;
    for (int i = 0; i <= 124; i++) {
        const u16 *a = oam + i * 4;
        if ((a[0] & 0xff00) != 0x300 || (a[1] & 0xc000) != 0xc000)
            continue;
        bool halves = a[2] == 128;
        if (!halves && a[2] != 0)
            continue;
        int count = halves ? 4 : 8;
        if (i + count > 128)
            continue;
        int j = 0;
        for (; j < count; j++) {
            const u16 *q = a + 4 * j;
            unsigned tile = ((j + (halves ? 2 : 0)) & 3) * 64;
            if ((q[0] & 0xff00) != 0x300 || (q[1] & 0xc000) != 0xc000 || q[2] != tile ||
                ((q[1] >> 9) & 31) != (j < (halves ? 2 : 4) ? 1 : 2))
                break;
        }
        if (j != count)
            continue;
        if (halves && !split && (a[1] & 511) != 31)
            continue;
        ballFirst = i;
        ballPieces = count;
        return;
    }
}
#endif
enum class WeatherPass { All, Only, Exclude };
template <bool prepare = false>
static void DrawSprites(GPU2D::Unit &u, int prio, bool composite, bool windowPass, int origin = 0,
                        int width = 256, WeatherPass weatherPass = WeatherPass::All) {
    // Detached HUDs and window masks have no underlying scene to blend with.
    unsigned behind = 0;
    if (composite) {
        behind = 0x20;
        for (unsigned bg = 0; bg < 4; bg++)
            if ((u.DispCnt & (0x100u << bg)) && (int)(u.BGCnt[bg] & 3) >= prio)
                behind |= 1u << bg;
    }
    u32 d = u.DispCnt;
    if (!(d & 0x1000))
        return;
    const u16 *oam = (const u16 *)&GPU::OAM[u.Num ? 0x400 : 0];
    const u8 *vram;
    u32 mask;
    u.GetOBJVRAM(*(u8 **)&vram, mask);
    for (int n = 127; n >= 0; n--) {
        const u16 *a = &oam[n * 4];
#ifdef PSPOKE_FULLDEX
        const bool weather = !u.Num && weatherSprites.contains(n);
        if ((weatherPass == WeatherPass::Only && !weather) ||
            (weatherPass == WeatherPass::Exclude && weather))
            continue;
#endif
        u32 smode = (a[0] >> 10) & 3;
        if (windowPass) {
            if (smode != 2)
                continue;
        } else {
            if (smode == 2 || smode == 3)
                continue;
            if (!prepare && ((a[2] >> 10) & 3) != (u32)prio)
                continue;
        }
        bool affine = a[0] & 0x100;
        if (!affine && (a[0] & 0x200))
            continue; // disabled
        u32 sizeparam = (a[0] >> 14) | ((a[1] & 0xC000) >> 12);
        int w = spritewidth[sizeparam], h = spriteheight[sizeparam];
        int bw = w, bh = h;
        if (affine && (a[0] & 0x200)) {
            bw <<= 1;
            bh <<= 1;
        }
        // On the right margin, OBJ positions 256..297 are still visible.
        int sx = a[1] & 0x1FF;
        if (sx >= origin + width)
            sx -= 512;
        sx -= origin;
#ifdef PSPOKE_FULLDEX
        if (weatherPass == WeatherPass::Only)
            sx = WeatherSprites::position(a[1] & 511, weatherSprites.visible[n].anchor, width);
#endif
        int sy = a[0] & 0xFF;
        if (sy + bh > 256)
            sy -= 256;
#ifdef PSPOKE_FULLDEX
        bool trainerPiece = !u.Num && !windowPass && weatherPass != WeatherPass::Only && ballFirst >= 0 &&
                            n >= ballFirst && n < ballFirst + ballPieces;
        if (trainerPiece) {
            if (n != ballFirst || prepare)
                continue;
            // Join the four cells before rotation. Rounding their centres or
            // clipping them individually opens seams at fractional rotations.
            const u16 *matrix = oam + 16 * ((a[1] >> 9) & 31);
            float pa = (s16)matrix[3] / 256.f, pb = (s16)matrix[7] / 256.f;
            float pc = (s16)matrix[11] / 256.f, pd = (s16)matrix[15] / 256.f;
            float det = pa * pd - pb * pc;
            if (det == 0)
                continue;
            u8 *image = (u8 *)(((uintptr_t)PSPNativeGUGetMemory(8192 + 63) + 63) & ~(uintptr_t)63);
            ObjPage::packTrainerBall(image, vram, mask, (d >> 20) & 3);
            sceKernelDcacheWritebackRange(image, 8192);
            UseClut(clutOBJ4[0], 15, 0);
            SetBlendAlpha(false, 0, 0);
            sceGuTexMode(GU_PSM_T4, 0, 0, 0);
            sceGuTexImage(0, 128, 128, 128, image);
            sceGuTexFlush();
            curTex = nullptr;
            curTexFmt = -1;
            V *quad = (V *)PSPNativeGUGetMemory(4 * sizeof(V));
            for (int k = 0; k < 4; k++) {
                int u = (k & 1) * 128, v = (k >> 1) * 128;
                float x = 128 + (pd * (u - 64) - pb * (v - 64)) / det;
                float y = 96 + (pa * (v - 64) - pc * (u - 64)) / det;
                quad[k] = {(s16)u, (s16)v, (s16)(x + 0.5f), (s16)(y + 0.5f), 0};
            }
            sceGuDrawArray(GU_TRIANGLE_STRIP, GU_TEXTURE_16BIT | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 4, 0,
                           quad);
            continue;
        }
#endif
        if (sx >= width || sy >= 192 || sx + bw <= 0 || sy + bh <= 0)
            continue;
        bool bpp8 = a[0] & 0x2000, hf = !affine && (a[1] & 0x1000), vf = !affine && (a[1] & 0x2000);
        u32 tilenum = a[2] & 0x3FF;
        u32 tilesX = w / 8, tilesY = h / 8;
        const unsigned firstTile = tilenum << ((d >> 20) & 3);
        // Present a complete leader cell in one draw. Keep fractional
        // transforms on the tiled path to preserve DS edge rounding.
        if (leaderWrites && !windowPass && !bpp8 && (d & 0x10) && w >= 32 && h >= 16) {
            const u16 *m = oam + 16 * ((a[1] >> 9) & 31);
            if (!affine || (m[3] == 256 && !m[7] && !m[11] && m[15] == 256)) {
                if constexpr (prepare)
                    continue; // Packed cells never read the tile atlas.
                int left = sx + (bw - w) / 2, top = sy + (bh - h) / 2;
                unsigned bytes = w * h / 2;
                u8 *image = (u8 *)(((uintptr_t)PSPNativeGUGetMemory(bytes + 63) + 63) & ~(uintptr_t)63);
                for (unsigned y = 0; y < tilesY; y++)
                    for (unsigned x = 0; x < tilesX; x++) {
                        const u8 *src = vram + (((firstTile + y * tilesX + x) * 32) & mask);
                        u8 *dst = image + y * 4 * w + x * 4;
                        for (unsigned j = 0; j < 8; j++)
                            memcpy(dst + j * (w / 2), src + 4 * j, 4);
                    }
                sceKernelDcacheWritebackRange(image, bytes);
                UseClut(clutOBJ4[0], 15, a[2] >> 12);
                SetBlendAlpha(Lighting::spriteAlpha(u.BlendCnt, smode, behind), u.EVA, u.EVB);
                sceGuTexMode(GU_PSM_T4, 0, 0, 0);
                sceGuTexImage(0, w, h, w, image);
                sceGuTexFlush();
                curTex = nullptr;
                curTexFmt = -1;
                V *v = (V *)PSPNativeGUGetMemory(2 * sizeof(V));
                v[0] = {(s16)(hf ? w : 0), (s16)(vf ? h : 0), (s16)left, (s16)top, 0};
                v[1] = {(s16)(hf ? 0 : w), (s16)(vf ? 0 : h), (s16)(left + w), (s16)(top + h), 0};
                sceGuDrawArray(GU_SPRITES, GU_TEXTURE_16BIT | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 2, 0, v);
                if (!hmCellPass)
                    ++leaderPieces;
                continue;
            }
        }
        if (!u.Num && !windowPass && !affine && !bpp8 && (d & 0x10) && w == 64 && h == 64 &&
            ObjPage::crosses64(firstTile)) {
            if (!packedObj[n]) {
                u8 *image = (u8 *)(((uintptr_t)PSPNativeGUGetMemory(2048 + 63) + 63) & ~(uintptr_t)63);
                ObjPage::pack64(image, vram, mask, firstTile);
                sceKernelDcacheWritebackRange(image, 2048);
                packedObj[n] = image;
            }
            if constexpr (prepare)
                continue;
            UseClut(clutOBJ4[0], 0x0F, a[2] >> 12);
            SetBlendAlpha(Lighting::spriteAlpha(u.BlendCnt, smode, behind), u.EVA, u.EVB);
            sceGuTexMode(GU_PSM_T4, 0, 0, 0);
            sceGuTexImage(0, 64, 64, 64, packedObj[n]);
            sceGuTexFlush();
            curTex = nullptr;
            curTexFmt = -1;
            V *v = (V *)PSPNativeGUGetMemory(2 * sizeof(V));
            v[0] = {(s16)(hf ? 64 : 0), (s16)(vf ? 64 : 0), (s16)sx, (s16)sy, 0};
            v[1] = {(s16)(hf ? 0 : 64), (s16)(vf ? 0 : 64), (s16)(sx + 64), (s16)(sy + 64), 0};
            sceGuDrawArray(GU_SPRITES, GU_TEXTURE_16BIT | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 2, 0, v);
            continue;
        }
#ifdef PSPOKE_FULLDEX
        // Thrown balls request double-size affine bounds. Keep ordinary
        // rotating sprites on their original atlas path.
        const u16 *rotation = oam + 16 * ((a[1] >> 9) & 31);
        if (affine && bw == 2 * w && !u.Num && !windowPass && (d & 0x10) && w == h && (w == 16 || w == 32) &&
            (rotation[7] || rotation[11]) && BattleSpriteScene()) {
            if constexpr (prepare)
                continue;
            if (!packedObj[n]) {
                unsigned bytes = bw * bh;
                u8 *image = (u8 *)(((uintptr_t)PSPNativeGUGetMemory(bytes + 63) + 63) & ~(uintptr_t)63);
                ObjPage::rotateBall(image, vram, mask, firstTile, w, bpp8, (s16)rotation[3], (s16)rotation[7],
                                    (s16)rotation[11], (s16)rotation[15]);
                sceKernelDcacheWritebackRange(image, bytes);
                packedObj[n] = image;
            }
            if (!bpp8)
                UseClut(clutOBJ4[0], 15, a[2] >> 12);
            else if (d & 0x80000000) {
                BuildClut(clutExt, u.GetOBJExtPal() + (a[2] >> 12) * 256, false);
                UseClut(clutExt, 255, 0);
                curClut = nullptr;
            } else
                UseClut(clutOBJ8[0], 255, 0);
            SetBlendAlpha(Lighting::spriteAlpha(u.BlendCnt, smode, behind), u.EVA, u.EVB);
            sceGuTexMode(GU_PSM_T8, 0, 0, 0);
            sceGuTexImage(0, bw, bh, bw, packedObj[n]);
            sceGuTexFlush();
            curTex = nullptr;
            curTexFmt = -1;
            V *v = (V *)PSPNativeGUGetMemory(2 * sizeof(V));
            v[0] = {0, 0, (s16)sx, (s16)sy, 0};
            v[1] = {(s16)bw, (s16)bh, (s16)(sx + bw), (s16)(sy + bh), 0};
            sceGuDrawArray(GU_SPRITES, GU_TEXTURE_16BIT | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 2, 0, v);
            continue;
        }
#endif
        auto tile = [&](u32 col, u32 row, u32 *tn) {
            const u32 idx = (d & 0x10)
                                ? (tilenum << ((d >> 20) & 3)) + ((row * tilesX + col) << (bpp8 ? 1 : 0))
                                : tilenum + row * 32 + (col << (bpp8 ? 1 : 0));
            return ObjTile(u.Num, idx * 32, bpp8, vram, mask, tn);
        };
        if constexpr (prepare) {
            u32 unused;
            for (u32 y = 0; y < tilesY; y++)
                for (u32 x = 0; x < tilesX; x++)
                    tile(x, y, &unused);
            continue;
        }
        if (!windowPass) {
            if (bpp8) {
                if (d & 0x80000000) {
                    BuildClut(clutExt, u.GetOBJExtPal() + (a[2] >> 12) * 256, false);
                    UseClut(clutExt, 0xFF, 0);
                    curClut = nullptr;
                } else
                    UseClut(clutOBJ8[u.Num], 0xFF, 0);
            } else
                UseClut(clutOBJ4[u.Num], 0x0F, a[2] >> 12);
            SetBlendAlpha(Lighting::spriteAlpha(u.BlendCnt, smode, behind), u.EVA, u.EVB);
        } else {
            if (bpp8)
                UseClut(clutOBJ8[u.Num], 0xFF, 0);
            else
                UseClut(clutOBJ4[u.Num], 0x0F, a[2] >> 12);
        }
        float inv[4] = {1, 0, 0, 1};
        float cx = sx + bw * 0.5f, cy = sy + bh * 0.5f, tcx = w * 0.5f, tcy = h * 0.5f;
        if (affine) {
            u32 pi = (a[1] >> 9) & 0x1F;
            float pa = (s16)oam[pi * 16 + 3] / 256.0f, pb = (s16)oam[pi * 16 + 7] / 256.0f,
                  pc = (s16)oam[pi * 16 + 11] / 256.0f, pd = (s16)oam[pi * 16 + 15] / 256.0f;
            float det = pa * pd - pb * pc;
            if (det == 0.0f)
                continue;
            float id = 1.0f / det;
            inv[0] = pd * id;
            inv[1] = -pb * id;
            inv[2] = -pc * id;
            inv[3] = pa * id;
            int x0 = sx < 0 ? 0 : sx, y0 = sy < 0 ? 0 : sy, x1 = sx + bw > width ? width : sx + bw,
                y1 = sy + bh > 192 ? 192 : sy + bh;
            sceGuScissor(x0, y0, x1, y1);
        }
        Batch b;
        b.v = (V *)PSPNativeGUGetMemory(sizeof(V) * 2 * 64);
        b.n = 0;
        TBatch tb;
        tb.v = affine ? (V *)PSPNativeGUGetMemory(sizeof(V) * 6 * 64) : nullptr;
        tb.n = 0;
        const u8 *curAtlas = nullptr;
        for (u32 ty = 0; ty < tilesY; ty++)
            for (u32 tx = 0; tx < tilesX; tx++) {
                u32 ctx = hf ? (tilesX - 1 - tx) : tx, cty = vf ? (tilesY - 1 - ty) : ty;
                u32 tn;
                u8 *atlas = tile(ctx, cty, &tn);
                if (atlas != curAtlas) {
                    if (curAtlas && leaderWrites)
                        leaderWrites->publish();
                    Flush(b);
                    FlushT(tb);
                    UseTexture(atlas, bpp8 ? GU_PSM_T8 : GU_PSM_T4);
                    curAtlas = atlas;
                }
                int u0 = (tn & 15) * 8, v0 = (tn >> 4) * 8;
                if (affine)
                    TileAffine(tb, cx, cy, tcx, tcy, inv, tx * 8, ty * 8, u0, v0);
                else {
                    int u1 = u0 + 8, v1 = v0 + 8;
                    if (hf) {
                        int t = u0;
                        u0 = u1;
                        u1 = t;
                    }
                    if (vf) {
                        int t = v0;
                        v0 = v1;
                        v1 = t;
                    }
                    Quad(b, sx + tx * 8, sy + ty * 8, u0, v0, u1, v1);
                }
            }
        if (leaderWrites)
            leaderWrites->publish();
        Flush(b);
        FlushT(tb);
        if (affine)
            sceGuScissor(0, 0, width, 192);
    }
}
// ---- windows via the GE stencil (alpha channel of the 8888 target) ----
// region codes (one per pixel): 0x10 outside, 0x0F OBJ window (DECR from 0x10), 0x40 WIN1, 0x20 WIN0.
// A layer allowed in a set of regions is tested with NOTEQUAL 0 and the union of the codes' bits.
static bool winActive = false;
static void FillRect(int x0, int y0, int x1, int y1, u32 color = 0) {
    if (x1 <= x0 || y1 <= y0)
        return;
    struct C {
        u32 c;
        s16 x, y, z;
    };
    C *v = (C *)PSPNativeGUGetMemory(2 * sizeof(C));
    v[0] = {color, (s16)x0, (s16)y0, 0};
    v[1] = {color, (s16)x1, (s16)y1, 0};
    sceGuDrawArray(GU_SPRITES, GU_COLOR_8888 | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 2, 0, v);
}
#ifdef PSPOKE_FULLDEX
static void DrawBrightness(unsigned, unsigned, s16, s16);
#include "fulldex.h"
static bool BattleSpriteScene() {
    return battleWide3D || (FullDex::stamp + 1 == frames &&
                            (FullDex::scene == FullDex::Arena || FullDex::scene == FullDex::First ||
                             FullDex::scene == FullDex::Ball));
}
#include "keyboard.h"
#endif

#ifdef PSPOKE_SOULSILVER
#include "../soulsilver-native-assets/renderer/ss_windows.h"
#endif
static void SetupWindows(GPU2D::Unit &u) {
#ifdef PSPOKE_SOULSILVER
    if (HasRowWindows(u)) {
        SetupRowWindows(u);
        return;
    }
#endif
    u32 d = u.DispCnt;
    winActive = (d & 0xE000) != 0;
    if (!winActive)
        return;
    sceGuPixelMask(0x00FFFFFF); // stencil (alpha) writes only
    sceGuEnable(GU_STENCIL_TEST);
    if (d & 0x8000) {
        sceGuStencilFunc(GU_EQUAL, 0x10, 0xFF);
        sceGuStencilOp(GU_KEEP, GU_KEEP, GU_DECR);
        DrawSprites(u, 0, false, true);
    }
    sceGuDisable(GU_TEXTURE_2D);
    sceGuDisable(GU_ALPHA_TEST);
    sceGuStencilOp(GU_REPLACE, GU_REPLACE, GU_REPLACE);
    for (int w = 1; w >= 0; --w)
        if (d & (0x2000u << w)) {
            sceGuStencilFunc(GU_ALWAYS, w ? 0x40 : 0x20, 0xFF);
#ifdef PSPOKE_FULLDEX
            const auto &rows = FullDex::windows[u.Num][w];
            if (rows.active) {
                rows.draw();
                continue;
            }
#endif
            const auto *coords = w ? u.Win1Coords : u.Win0Coords;
            const int right = coords[0] && !coords[1] ? 256 : coords[1];
            FillRect(coords[0], coords[2], right, coords[3]);
        }
    sceGuPixelMask(0xFF000000); // colour writes only from now on
    sceGuStencilOp(GU_KEEP, GU_KEEP, GU_KEEP);
    sceGuEnable(GU_TEXTURE_2D);
    sceGuEnable(GU_ALPHA_TEST);
}
// allowed-region mask for layer bit `layer` (0-3 BG, 4 OBJ)
static bool dexFadeActive;
#ifdef PSPOKE_FULLDEX
// State 3 loads the banner once. After the window reveal only the
// scroll and palette animate. Reuse BG3's existing 64 KiB atlas as a
// linear indexed image, keeping palette changes live through the CLUT.
static bool DrawLeaderBar(GPU2D::Unit &u, bool blend) {
    if (FullDex::gymState < 5 || u.BGCnt[3] != 0x208 || u.BGYPos[3] || (u.DispCnt & 0x3f000000))
        return false;
    Atlas &a = bgAtlas[0][3];
    u8 *image = AtlasData(a);
    if (AtlasIsFallback(image))
        return false;
    static unsigned last;
    static int top, bottom;
    if (!last || last + 1 != frameGen || a.gen != last) {
        u8 *vram;
        u32 mask;
        u.GetBGVRAM(vram, mask);
        top = 192;
        bottom = 0;
        memset(image, 0, 256 * 192);
        u8 visible[1024] = {};
        for (int y = 0; y < 192; y += 8)
            for (int x = 0; x < 256; x += 8) {
                unsigned entry = *(const u16 *)(vram + ((0x1000 + y * 8 + x / 4) & mask));
                const u8 *tile = vram + ((0x8000 + 32 * (entry & 1023)) & mask);
                u8 &state = visible[entry & 1023];
                if (!state) {
                    const u32 *words = (const u32 *)tile;
                    state = 1;
                    for (int k = 0; k < 8; k++)
                        if (words[k]) {
                            state = 2;
                            break;
                        }
                }
                if (state == 1)
                    continue;
                unsigned bank = (entry >> 12) << 4;
                for (int j = 0; j < 8; j++) {
                    const u8 *line = tile + 4 * ((entry & 0x800) ? 7 - j : j);
                    for (int i = 0; i < 8; i++) {
                        int col = (entry & 0x400) ? 7 - i : i;
                        unsigned value = (line[col / 2] >> (4 * (col & 1))) & 15;
                        image[(y + j) * 256 + x + i] = bank | value;
                    }
                }
                if (y < top)
                    top = y;
                bottom = y + 8;
            }
        sceKernelDcacheWritebackRange(image, 256 * 192);
        sceGuTexFlush();
    }
    a.source = nullptr; // Not a tile atlas for BuildBGAtlas.
    last = a.gen = frameGen;
    FullDex::barTop = top > 0 ? (top - 1) * 272 / 192 : 0;
    FullDex::barBottom = bottom < 192 ? ((bottom + 1) * 272 + 191) / 192 : 272;
    if (bottom <= top || (blend && !u.EVA && u.EVB >= 16))
        return true;
    SetBlendAlpha(blend, u.EVA, u.EVB);
    UseClut(clutBG4[0], 255, 0);
    sceGuTexMode(GU_PSM_T8, 0, 0, 0);
    sceGuTexImage(0, 256, 256, 256, image);
    curTex = nullptr;
    curTexFmt = -1;
    V *v = (V *)PSPNativeGUGetMemory(16 * sizeof(V));
    int n = 0;
    for (int x = 0; x < 340;) {
        int src = (u.BGXPos[3] + x) & 255;
        int span = 256 - src;
        if (span > 64)
            span = 64;
        if (span > 340 - x)
            span = 340 - x;
        v[n++] = {(s16)src, (s16)top, (s16)x, (s16)top, 0};
        v[n++] = {(s16)(src + span), (s16)bottom, (s16)(x + span), (s16)bottom, 0};
        x += span;
    }
    sceGuDrawArray(GU_SPRITES, GU_TEXTURE_16BIT | GU_VERTEX_16BIT | GU_TRANSFORM_2D, n, 0, v);
    return true;
}
#endif
static void LayerStencil(GPU2D::Unit &u, int layer) {
    if (winActive && HasRowWindows(u)) {
        sceGuEnable(GU_STENCIL_TEST);
        sceGuStencilFunc(GU_NOTEQUAL, 0, 1u << layer);
        return;
    }
#ifdef PSPOKE_FULLDEX
    if (u.Num == 0 && (FullDex::world || (FullDex::starterActive() && FullDex::hud) || FullDex::levelCard)) {
        sceGuEnable(GU_STENCIL_TEST);
        sceGuStencilFunc(GU_ALWAYS, 255, 255);
        sceGuStencilOp(GU_KEEP, GU_KEEP, GU_REPLACE);
        return;
    }
#endif
    if (!winActive && !dexFadeActive) {
        sceGuDisable(GU_STENCIL_TEST);
        return;
    }
    u32 d = u.DispCnt;
    u32 m = 0;
    if ((d & 0x2000) && (u.WinCnt[0] & (1u << layer)))
        m |= 0x20;
    if ((d & 0x4000) && (u.WinCnt[1] & (1u << layer)))
        m |= 0x40;
    if ((d & 0x8000) && (u.WinCnt[3] & (1u << layer)))
        m |= 0x0F;
    if (u.WinCnt[2] & (1u << layer))
        m |= 0x10;
    sceGuEnable(GU_STENCIL_TEST);
    if (dexFadeActive) {
        // Record the topmost visible layer only where a texel passes alpha
        // and window tests. Preserve the window bits for subsequent layers.
        sceGuPixelMask(0x7f000000);
        sceGuStencilFunc(winActive ? GU_NOTEQUAL : GU_ALWAYS, Lighting::protectedPixel(u.BlendCnt, layer),
                         winActive ? m : 0xff);
        sceGuStencilOp(GU_KEEP, GU_KEEP, GU_REPLACE);
    } else {
        sceGuStencilFunc(GU_NOTEQUAL, 0, m);
        sceGuStencilOp(GU_KEEP, GU_KEEP, GU_KEEP);
    }
}
static void DrawBrightness(unsigned mode, unsigned factor, s16 w = 256, s16 h = 192) {
    if (!mode || mode > 2 || !factor)
        return;
    u32 a = Lighting::coefficient(factor);
    u32 col = (mode == 1 ? 0x00FFFFFF : 0) | (a << 24);
    sceGuDisable(GU_TEXTURE_2D);
    sceGuEnable(GU_BLEND);
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
    struct C {
        u32 c;
        s16 x, y, z;
    };
    C *v = (C *)PSPNativeGUGetMemory(2 * sizeof(C));
    v[0] = {col, 0, 0, 0};
    v[1] = {col, w, h, 0};
    sceGuDrawArray(GU_SPRITES, GU_COLOR_8888 | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 2, 0, v);
    sceGuDisable(GU_BLEND);
    sceGuEnable(GU_TEXTURE_2D);
}
#ifdef PSPOKE_FULLDEX
// The DS switches BG3 to a captured bitmap in League introductions.
// Cache the last complete PSP frame once, before the flash and VRAM remap.
static bool elitePass;
static void DrawEliteIntro(GPU2D::Unit &u) {
    constexpr int width = FullDex::arenaWidth, margin = (width - 256) / 2;
    static_assert(FullDex::fieldOverlay + FullDex::arenaStride * 192 * 4 <= 0x200000);
    // Both DS engine buffers are unused during this single-screen pass.
    // Scale the room once into their contiguous space, then copy within EDRAM.
    constexpr int stride = FullDex::arenaStride;
    static_assert(VRAM_ENGINE[0] + stride * 192 * 4 <= FullDex::fieldOverlay);
    auto *edram = (u8 *)sceGeEdramGetAddr();
    sceGuScissor(0, 0, width, 192);
    sceGuDisable(GU_ALPHA_TEST);
    if (!FullDex::eliteSaved) {
        sceGuDrawBufferList(GU_PSM_8888, (void *)VRAM_ENGINE[0], stride);
        sceGuTexMode(GU_PSM_8888, 0, 0, 0);
        sceGuTexImage(0, 512, 512, 512, edram + (displayOffset ^ 0x88000));
        sceGuTexFlush();
        V *v = (V *)PSPNativeGUGetMemory(2 * sizeof(V));
        const bool native = displayMode == 3;
        v[0] = {(s16)(native ? 70 : 0), (s16)(native ? 40 : 0), 0, 0, 0};
        v[1] = {(s16)(native ? 410 : 480), (s16)(native ? 232 : 272), width, 192, 0};
        sceGuDrawArray(GU_SPRITES, GU_TEXTURE_16BIT | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 2, 0, v);
        FullDex::eliteSaved = true;
    }
    sceGuDrawBufferList(GU_PSM_8888, (void *)FullDex::fieldOverlay, stride);
    sceGuCopyImage(GU_PSM_8888, 0, 0, width, 192, stride, edram + VRAM_ENGINE[0], 0, 0, stride,
                   edram + FullDex::fieldOverlay);
    sceGuTexSync();
    if (FullDex::eliteState < 5)
        return;
    // Keep the name and both trainers on the same square-pixel grid.
    // Their off-screen entry and exit positions can use both margins.
    sceGuEnable(GU_ALPHA_TEST);
    ObjWrites writes = {};
    leaderWrites = &writes;
    DrawSprites<true>(u, 0, false, false, -margin, width);
    writes.publish();
    sceGuTexFlush();
    for (int priority = 3; priority >= 0; --priority) {
        if ((u.DispCnt & 0x108) == 0x108 && (u.BGCnt[0] & 3) == priority && FullDex::eliteState >= 6) {
            // The particle system replaces the field camera. Its black clear
            // contributes no light to the captured room.
            sceGuTexMode(GU_PSM_8888, 0, 0, 0);
            sceGuTexImage(0, sceneStride == 256 ? 256 : 512, 256, sceneStride,
                          (u8 *)sceGeEdramGetAddr() + VRAM_3D);
            sceGuEnable(GU_BLEND);
            sceGuBlendFunc(GU_ADD, GU_FIX, GU_FIX, 0xffffff, 0xffffff);
            V *fx = (V *)PSPNativeGUGetMemory(2 * sizeof(V));
            fx[0] = {0, 0, 0, 0, 0};
            fx[1] = {(s16)sceneWidth, 192, width, 192, 0};
            sceGuDrawArray(GU_SPRITES, GU_TEXTURE_16BIT | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 2, 0, fx);
            sceGuDisable(GU_BLEND);
            curTex = nullptr;
            curTexFmt = -1;
        }
        if ((u.DispCnt & 0x400) && (u.BGCnt[2] & 3) == priority) {
            const int nameOrigin = margin + FullDex::FullDexEliteShift();
            sceGuScissor(nameOrigin + 168, 104, 88, 16);
            DrawTextBG(u, 2, false, -nameOrigin, width);
            sceGuScissor(0, 0, width, 192);
        }
        DrawSprites(u, priority, true, false, -margin, width);
    }
    leaderWrites = nullptr;
}
// Scratch for transparent DS-resolution overlays, immediately after engine B.
static void BeginFullDexOverlay(bool card = false) {
    // On the stat screen the touch panel is hidden. Use its buffer for the card.
    const unsigned offset = card ? VRAM_ENGINE[1] : 0x1b8000;
    (card ? FullDex::levelCard : FullDex::hud) = (u8 *)sceGeEdramGetAddr() + offset;
    sceGuDrawBufferList(GU_PSM_8888, (void *)offset, 256);
    sceGuPixelMask(0);
    sceGuClearColor(0);
    sceGuClearStencil(0);
    sceGuClear(GU_COLOR_BUFFER_BIT | GU_STENCIL_BUFFER_BIT);
    sceGuEnable(GU_STENCIL_TEST);
    sceGuStencilFunc(GU_ALWAYS, 255, 255);
    sceGuStencilOp(GU_KEEP, GU_KEEP, GU_REPLACE);
}

// Pack the two 42-pixel margins into the final 96 KiB of EDRAM.
// Use the same priority order as the centre, including the moving grass,
// trainers and platforms. Priority-zero sprites belong to the separate HUD.
static void DrawBattleSides(GPU2D::Unit &u) {
    const unsigned shown = winActive ? u.WinCnt[2] : 0x3f;
    const bool blend = ((u.BlendCnt >> 6) & 3) == 1;
    unsigned maps = 0;
    for (int bg = 1; bg <= 3; bg++)
        if ((u.DispCnt & (0x100u << bg)) && (shown & (1u << bg)) && (u.BGCnt[bg] & 0x4000) &&
            IsTextBG(u.DispCnt, bg))
            maps |= 1u << bg;
    if (!maps)
        return;
    constexpr unsigned offset = 0x1e8000;
    FullDex::sides = (u8 *)sceGeEdramGetAddr() + offset;
    sceGuPixelMask(0);
    sceGuDisable(GU_STENCIL_TEST);
    for (int side = 0; side < 2; side++) {
        // Draw real neighbouring pixels into the guards, including moving layers.
        constexpr int span = FullDex::marginSpan;
        const int origin = (side ? 256 : -FullDex::marginWidth) - FullDex::marginGuard;
        sceGuDrawBufferList(GU_PSM_8888, (void *)(offset + side * FullDex::marginSlot * 4), 128);
        sceGuScissor(0, 0, span, 192);
        sceGuClearColor(0xff101010);
        sceGuClear(GU_COLOR_BUFFER_BIT);
        for (int prio = 3; prio >= 0; prio--) {
            for (int bg = 3; bg >= 1; bg--)
                if ((maps & (1u << bg)) && (u.BGCnt[bg] & 3) == (unsigned)prio)
                    DrawTextBG(u, bg, blend && (u.BlendCnt & (1u << bg)), origin, span);
            if (battleWide3D && (u.DispCnt & 0x108) == 0x108 && (shown & 1) &&
                (u.BGCnt[0] & 3) == (unsigned)prio)
                Draw3DLayer(blend, origin, span);
            if (prio && !FullDex::levelCard && (shown & 16))
                DrawSprites(u, prio, true, false, origin, span);
        }
    }
    sceGuScissor(0, 0, 256, 192);
}
#endif
// render one engine with the GE into its VRAM buffer
static void RenderEngineGE(GPU2D::Unit &u, bool splitHud = false) {
    int e = u.Num;
    sceGuDrawBufferList(GU_PSM_8888, (void *)VRAM_ENGINE[e], 256);
    sceGuOffset(2048 - 128, 2048 - 96);
    sceGuViewport(2048, 2048, 256, 192);
    sceGuScissor(0, 0, 256, 192);
    sceGuEnable(GU_SCISSOR_TEST);
    sceGuDisable(GU_DEPTH_TEST);
    sceGuDisable(GU_STENCIL_TEST);
    sceGuDisable(GU_CULL_FACE);
    sceGuDisable(GU_BLEND);
    sceGuDisable(GU_LIGHTING);
#ifdef PSPOKE_FULLDEX
    // Saturated master brightness replaces every pixel. Captures use the
    // software path, and a split HUD still needs its separate textures.
    const unsigned brightness = u.MasterBrightness;
    const unsigned effect = (brightness >> 14) & 3;
    if (!(elitePass && !e) && !splitHud && (brightness & 31) >= 16 && (effect == 1 || effect == 2)) {
        sceGuPixelMask(0);
        sceGuClearColor(effect == 1 ? 0xffffffff : 0xff000000);
        sceGuClear(GU_COLOR_BUFFER_BIT);
        return;
    }
#endif
    BuildClut(clutBG4[e], (const u16 *)&GPU::Palette[e ? 0x400 : 0], true);
    BuildClut(clutBG8[e], (const u16 *)&GPU::Palette[e ? 0x400 : 0], false);
    BuildClut(clutOBJ4[e], (const u16 *)&GPU::Palette[e ? 0x600 : 0x200], true);
    BuildClut(clutOBJ8[e], (const u16 *)&GPU::Palette[e ? 0x600 : 0x200], false);
    u16 bd = ((const u16 *)&GPU::Palette[e ? 0x400 : 0])[0];
    u32 r = (bd & 0x1F) << 3, g = ((bd >> 5) & 0x1F) << 3, b = ((bd >> 10) & 0x1F) << 3;
    sceGuPixelMask(0);
    sceGuClearStencil(0x10);
    sceGuEnable(GU_TEXTURE_2D);
    sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGBA);
    sceGuTexFilter(GU_NEAREST, GU_NEAREST);
    sceGuTexWrap(GU_CLAMP, GU_CLAMP);
    sceGuEnable(GU_ALPHA_TEST);
    sceGuAlphaFunc(GU_GREATER, 0, 0xFF);
    curClut = nullptr;
    curClutMask = -1;
    curBank = -1;
    curTex = nullptr;
    curTexFmt = -1;
#ifdef PSPOKE_FULLDEX
    if (!e && elitePass) {
        DrawEliteIntro(u);
        return;
    }
#endif
    sceGuClearColor(0xFF000000 | (b << 16) | (g << 8) | r);
    sceGuClear(GU_COLOR_BUFFER_BIT | GU_STENCIL_BUFFER_BIT);
#ifdef PSPOKE_FULLDEX
    // The Town Map uses a single window with every layer visible inside
    // and only the backdrop outside. Compose the complete map first so
    // the marker sprites use the same path as on the fully opened map.
    // The HM window shows BG3 and OBJ inside, and every layer except
    // BG3 outside. Objects remain visible on both sides of the wipe.
    const bool hm = !e && fieldWide3D && FullDexFieldActive() && !mode && (reg16(0x304) & 0x8000) &&
                    (u.DispCnt & 0xf808) == 0x3808 && (u.WinCnt[0] & 63) == 0x18 &&
                    (u.WinCnt[2] & 63) == 0x37 && u.Win0Coords[1] == 255 && !FullDex::sliceHeight;
    const bool mapReveal = !e && !splitHud && (u.DispCnt & 0xffff) == 0x3f10 && u.BlendCnt == 0x0844 &&
                           u.EVA == 16 && u.EVB == 4 && u.BGCnt[2] == 0x1d02 && u.BGCnt[3] == 0x1c03 &&
                           (u.WinCnt[0] & 0x3f) == 0x3f && !(u.WinCnt[2] & 0x1f);
    if (mapReveal) {
        DrawSprites<true>(u, 0, false, false);
        sceGuTexFlush();
    }
    // Populate shared OBJ textures before the first draw samples them. A
    // throwing pose can span the centre and a separately drawn side strip.
    if (splitHud && FullDex::battlePanel()) {
        DrawSprites<true>(u, 0, false, false, -FullDex::marginWidth - FullDex::marginGuard,
                          FullDex::arenaWidth + 2 * FullDex::marginGuard);
        sceGuTexFlush();
    }
#endif
    dexFadeActive = false;
#ifdef PSPOKE_FULLDEX
    dexFadeActive = !e && FullDex::stamp == frames && FullDex::scene == FullDex::Pair && u.EVY &&
                    Lighting::dexFade(u.BlendCnt);
#endif
#ifdef PSPOKE_FULLDEX
#ifdef PSPOKE_SOULSILVER
    const bool fieldWipe = !e && fieldWide3D && FullDexFieldActive() && !mode && !FullDex::sliceHeight &&
                           (u.DispCnt & 0x108) == 0x108 && (u.BlendCnt & 0x80) == 0 &&
                           (reg16(0x304) & 0x8000) && PrepareFieldWipe(u);
#else
    constexpr bool fieldWipe = false;
#endif
    if (mapReveal || hm || fieldWipe) {
        winActive = false;
        sceGuPixelMask(0xff000000);
    } else
#endif
        SetupWindows(u);
    u32 d = u.DispCnt;
    unsigned bmode = (u.BlendCnt >> 6) & 3;
    u32 first = u.BlendCnt & 0x3F;
    bool blend1 = bmode == 1;
#ifdef PSPOKE_FULLDEX
    // Draw weather once on the freshly rendered map when opening the menu.
    // Later frames already contain both the particles and the BG2 weather.
    const bool retainedField = !e && keepPausedField && FullDexFieldActive();
    // HGSS eclipse and fog layers can precede BG0 in the priority walk.
    // Decide whether the field can be split before visiting any of its layers.
    const bool splitField = (!FullDex::sliceHeight || FullDex::sliceHeight == 96) && FullDexFieldActive() &&
                            !battleWide3D && !mode && !winActive && (fieldWipe || !HasRowWindows(u)) &&
                            (bmode < 2 || (FullDex::gymBanner() && bmode == 3 && first == 0x21)) &&
                            (reg16(0x304) & 0x8000);
    // The trade background is full strength plus a fraction of BG3.
    // Add the lit rings over BG2 so transparent gaps in BG3 never
    // mix the backdrop into the scene. Black entries contribute zero.
    const bool tradePulse = (d & 0x40000c00) == 0x40000c00 && u.BlendCnt == 0x0c44 && u.EVA == 16 &&
                            TradeMap(u, 2) && TradeMap(u, 3);
#endif
    for (int prio = 3; prio >= 0; prio--) {
        for (int bg = 3; bg >= 0; bg--) {
            if (!(d & (0x100u << bg)))
                continue;
            if ((u.BGCnt[bg] & 3) != (u32)prio)
                continue;
#ifdef PSPOKE_FULLDEX
            if (hm && bg == 3)
                continue;
            if (tradePulse && bg >= 2) {
                if (bg == 2) {
                    DrawAffineBG(u, 2, false);
                    DrawAffineBG(u, 3, true, true);
                }
                continue;
            }
#endif
            bool bl = blend1 && (first & (1u << bg));
#ifdef PSPOKE_FULLDEX
            // A DS background cannot be its own second target. The Pokédex
            // pulses BG1 over BG3 with BG3 also in the first-target mask.
            if (bl && !(((u.BlendCnt >> 8) & 0x3f) & ~(1u << bg)))
                bl = false;
#endif
#ifdef PSPOKE_FULLDEX
            // Field weather may blend BG2 against BG0/backdrop, or use an
            // unblended scrolling tile layer (e.g. a blizzard). Draw into the
            // completed world before scaling, keeping menus on their own plane.
            // The area filter reuses depth memory, so a deferred mask there
            // would sample the horizontal scale pass as a second, shifted world.
            const bool fieldBG2 = !e && bg == 2 && (d & 0x108) == 0x108 && splitField &&
                                  !FullDex::gymBanner() && IsTextBG(d, bg);
            const bool aperture = weatherBackground.aperture();
            if (fieldBG2 && !aperture &&
                (weatherBackground.tiled() || u.BlendCnt == 0x2144)) {
                if (retainedField)
                    continue;
                sceGuDrawBufferList(GU_PSM_8888, (void *)VRAM_3D, sceneStride);
                sceGuScissor(0, 0, sceneWidth, 192);
                sceGuDisable(GU_STENCIL_TEST);
                sceGuPixelMask(0xff000000); // retain mesh coverage for crack repair
                DrawTextBG(u, 2, bl, WeatherSprites::backgroundOrigin(sceneWidth), sceneWidth);
                sceGuPixelMask(0);
                sceGuScissor(0, 0, 256, 192);
                sceGuDrawBufferList(GU_PSM_8888, (void *)VRAM_ENGINE[e], 256);
                continue;
            }
            // Flash is screen-relative. Keep the circular aperture centred.
            if (fieldBG2 && u.BlendCnt == 0 && (aperture || (u.BGCnt[2] == 0x0115 && (u.BGCnt[0] & 3) == 2)) &&
                (u.BGCnt[3] & 3) == 0) {
                constexpr unsigned base = FullDex::fieldOverlay;
                FullDex::flashMask = (u8 *)sceGeEdramGetAddr() + base;
                sceGuDrawBufferList(GU_PSM_8888, (void *)base, 256);
                sceGuPixelMask(0);
                sceGuClearColor(0);
                sceGuClearStencil(0);
                sceGuClear(GU_COLOR_BUFFER_BIT | GU_STENCIL_BUFFER_BIT);
                LayerStencil(u, bg);
                DrawTextBG(u, bg, false);
                sceGuDrawBufferList(GU_PSM_8888, (void *)VRAM_ENGINE[e], 256);
                continue;
            }
            // Render BG3 once from the scrolling map, independently of the VS and
            // portrait sprites. The completed field no longer needs its depth buffer.
            if (!e && bg == 3 && FullDex::gymBanner() && FullDex::world && IsTextBG(d, bg)) {
                constexpr unsigned base = FullDex::fieldOverlay;
                static_assert(base + 384 * 192 * 4 <= 0x200000);
                FullDex::banner = (u8 *)sceGeEdramGetAddr() + base;
                sceGuDrawBufferList(GU_PSM_8888, (void *)base, 384);
                sceGuScissor(0, 0, 340, 192);
                sceGuPixelMask(0);
                sceGuClearColor(0);
                sceGuClearStencil(0);
                sceGuClear(GU_COLOR_BUFFER_BIT | GU_STENCIL_BUFFER_BIT);
                LayerStencil(u, bg);
                FullDex::barTop = FullDex::barBottom = 0;
                if (!DrawLeaderBar(u, bl))
                    DrawTextBG(u, bg, bl, 0, 340);
                sceGuDrawBufferList(GU_PSM_8888, (void *)VRAM_ENGINE[e], 256);
                sceGuScissor(0, 0, 256, 192);
                continue;
            }
#endif
            LayerStencil(u, bg);
#ifdef PSPOKE_SOULSILVER
            if (!e && bg == 3 && ssTransition.visible) {
                // The GE snapshot is opaque. Keep the live sprites, windows
                // and 3D effects on their original priority layers.
                sceGuDisable(GU_BLEND);
                sceGuTexMode(GU_PSM_8888, 0, 0, 0);
                sceGuTexImage(0, 256, 256, 256, FullDex::gymBackdrop);
                sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGB);
                sceGuTexFlush();
                V *v = (V *)PSPNativeGUGetMemory(2 * sizeof(V));
                v[0] = {0, 0, 0, 0, 0};
                v[1] = {256, 192, 256, 192, 0};
                sceGuDrawArray(GU_SPRITES, GU_TEXTURE_16BIT | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 2, nullptr, v);
                sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGBA);
                curTex = nullptr;
                curTexFmt = -1;
                continue;
            }
#endif
            if (e == 0 && bg == 0 && (d & 8)) {
#ifdef PSPOKE_FULLDEX
                // On a normal field frame the world is opaque behind the menu layers.
                // Start a transparent foreground here. Preserve the normal compositor
                // for windows, display captures and manual screen layouts.
                if (splitField) {
                    FullDex::world = (u8 *)sceGeEdramGetAddr() + VRAM_3D;
#ifdef PSPOKE_SOULSILVER
                    fieldWipeActive = fieldWipe;
#endif
                    sceGuClearStencil(0);
                    sceGuClear(GU_STENCIL_BUFFER_BIT);
                } else
                    // Keep the wide starter preview intact until presentation. Sampling
                    // it into engine A here would discard every fourth sprite column.
                    if (splitHud && FullDex::starterActive() && fieldWide3D && !winActive)
                        FullDex::world = (u8 *)sceGeEdramGetAddr() + VRAM_3D;
                    else
#endif
                        Draw3DLayer(bl);
#ifdef PSPOKE_FULLDEX
                // Starter BG2 sits behind the 3D case. Preserve both, then draw
                // cursor sprites and BG1/BG3 windows at normal DS proportions.
                if (splitHud && FullDex::starterActive())
                    BeginFullDexOverlay();
#endif
            } else if (IsTextBG(d, bg))
                DrawTextBG(u, bg, bl);
            else
                DrawAffineBG(u, bg, bl);
        }
#ifdef PSPOKE_FULLDEX
        // Platinum moves gauges to priority 2 while displaying level stats.
        // The card begins after BG1 and includes OBJ1, BG2 and OBJ0.
        if (splitHud && FullDex::battlePanel() && FullDex::levelPanel() && prio <= 2) {
            if (prio == 2)
                BeginFullDexOverlay();
            if (prio == 1)
                BeginFullDexOverlay(true);
            DrawSprites(u, prio, false, false);
            if (prio != 1)
                sceGuDrawBufferList(GU_PSM_8888, (void *)VRAM_ENGINE[e], 256);
            continue;
        }
        if (splitHud && prio == 0 && FullDex::battlePanel()) {
            // The health boxes are priority-zero sprites. Keep their original
            // pixel proportions in a separate, transparent 256x192 GE target.
            BeginFullDexOverlay();
            DrawSprites(u, 0, false, false);
            sceGuDrawBufferList(GU_PSM_8888, (void *)VRAM_ENGINE[e], 256);
            continue;
        }
#endif
#ifdef PSPOKE_FULLDEX
        if (hm)
            continue;
#endif
#ifdef PSPOKE_FULLDEX
        // Weather objects are screen-space effects, not HUD sprites. Composite
        // them into the expanded world at their original layer priority; the
        // field scaler then covers the whole display without touching the UI.
        const bool wideWeather = !e && fieldWide3D && FullDexFieldActive() && FullDex::world &&
                                 !FullDex::gymBanner() && weatherSprites.any();
        if (wideWeather && !retainedField) {
            sceGuDrawBufferList(GU_PSM_8888, (void *)VRAM_3D, sceneStride);
            sceGuScissor(0, 0, sceneWidth, 192);
            sceGuDisable(GU_STENCIL_TEST);
            sceGuPixelMask(0xff000000);
            DrawSprites(u, prio, true, false, 0, sceneWidth, WeatherPass::Only);
            sceGuPixelMask(0);
            sceGuScissor(0, 0, 256, 192);
            sceGuDrawBufferList(GU_PSM_8888, (void *)VRAM_ENGINE[e], 256);
        }
#endif
        LayerStencil(u, 4);
#ifdef PSPOKE_FULLDEX
        ObjWrites writes = {};
        if (!e && FullDex::gymBanner())
            leaderWrites = &writes;
#endif
#ifdef PSPOKE_FULLDEX
        DrawSprites(u, prio, true, false, 0, 256,
                    wideWeather || retainedField ? WeatherPass::Exclude : WeatherPass::All);
#else
        DrawSprites(u, prio, true, false);
#endif
#ifdef PSPOKE_FULLDEX
        leaderWrites = nullptr;
#endif
    }
#ifdef PSPOKE_FULLDEX
    if (mapReveal) {
        // Keep the original window rows and timing. The outside stencil
        // was initialized to 0x10 and preserved during layer composition.
        sceGuDisable(GU_BLEND);
        SetupWindows(u);
        sceGuStencilFunc(GU_EQUAL, 0x10, 0xff);
        sceGuDisable(GU_TEXTURE_2D);
        sceGuDisable(GU_ALPHA_TEST);
        FillRect(0, 0, 256, 192, 0xff000000 | (b << 16) | (g << 8) | r);
        sceGuEnable(GU_TEXTURE_2D);
        winActive = false;
    }
    if (hm) {
        // The 3D pass has finished. Use its depth buffer for the full
        // widescreen ribbon, including sprites crossing the DS boundaries.
        constexpr int width = FullDex::arenaWidth;
        FullDex::hmSprites = (u8 *)sceGeEdramGetAddr() + FullDex::fieldOverlay;
        sceGuDrawBufferList(GU_PSM_8888, (void *)FullDex::fieldOverlay, FullDex::arenaStride);
        sceGuScissor(0, 0, width, 192);
        sceGuPixelMask(0);
        sceGuClearColor(0);
        sceGuClearStencil(0);
        sceGuClear(GU_COLOR_BUFFER_BIT | GU_STENCIL_BUFFER_BIT);
        sceGuEnable(GU_STENCIL_TEST);
        sceGuStencilFunc(GU_ALWAYS, 255, 255);
        sceGuStencilOp(GU_KEEP, GU_KEEP, GU_REPLACE);
        const auto *c = u.Win0Coords;
        int left = c[0] * width / 255;
        // Keep the two edges symmetric about the DS centre line.
        const int bottom = 192 - int(c[2]);
        if (bottom > c[2] && left < width) {
            sceGuScissor(left, c[2], width - left, bottom - c[2]);
            sceGuDisable(GU_TEXTURE_2D);
            sceGuDisable(GU_ALPHA_TEST);
            sceGuDisable(GU_BLEND);
            FillRect(left, c[2], width, bottom, 0xff000000);
            sceGuEnable(GU_TEXTURE_2D);
            sceGuEnable(GU_ALPHA_TEST);
            DrawTextBG(u, 3, false, -FullDex::marginWidth, width);
        }
        sceGuScissor(0, 0, width, 192);
        ObjWrites hmWrites = {};
        hmCellPass = true;
        leaderWrites = &hmWrites;
        for (int priority = 3; priority >= 0; --priority)
            DrawSprites(u, priority, false, false, -FullDex::marginWidth, width);
        leaderWrites = nullptr;
        hmCellPass = false;
        sceGuScissor(0, 0, 256, 192);
        sceGuDrawBufferList(GU_PSM_8888, (void *)VRAM_ENGINE[e], 256);
    }
    if (splitHud && FullDex::battlePanel())
        DrawBattleSides(u);
#endif
    sceGuDisable(GU_STENCIL_TEST);
    sceGuPixelMask(0);
    sceGuDisable(GU_BLEND);
    sceGuDisable(GU_ALPHA_TEST);
#ifdef PSPOKE_FULLDEX
    // Keep the arena and its HUD on the same grid during battle flashes.
    if (!e && splitHud && FullDex::scene == FullDex::Arena && bmode >= 2 && first)
        return;
    if (!e && FullDex::world && FullDex::gymBanner() && bmode == 3 && first == 0x21)
        FullDex::gymDim = u.EVY;
    else
#endif
        if (bmode >= 2 && first) {
        if (dexFadeActive) {
            sceGuEnable(GU_STENCIL_TEST);
            sceGuStencilFunc(GU_EQUAL, 0, 0x80);
            sceGuStencilOp(GU_KEEP, GU_KEEP, GU_KEEP);
        }
        DrawBrightness(bmode == 2 ? 1 : 2, u.EVY);
        sceGuDisable(GU_STENCIL_TEST);
    }
#ifdef PSPOKE_FULLDEX
    if (e == 0 && (FullDex::world || splitHud))
        return; // apply master fade after composition
#endif
    unsigned mb = u.MasterBrightness;
    DrawBrightness((mb >> 14) & 3, mb & 0x1F);
    sceGuDisable(GU_TEXTURE_2D);
}
#if defined(PSPOKE_FULLDEX)
extern "C" unsigned PSPNativeVramPageGen[];
static CaptureHistory captureHistory;
static_assert(VRAM_ENGINE[1] + 256 * 192 * 4 <= CaptureHistory::base);

// Present has already waited for the preceding GE lists. CPU access to
// EDRAM uses the uncached alias and only occurs at capture boundaries.
static void PrepareCaptureHistory(bool active) {
    auto &h = captureHistory;
    if (!active && !h.valid)
        return;
    h.observe(PSPNativeVramPageGen + 0x40000 / 4096);
    auto *edram = reinterpret_cast<u8 *>(reinterpret_cast<uintptr_t>(sceGeEdramGetAddr()) | 0x40000000u);
    if (active && !h.valid) {
        memcpy(edram + h.previous(), GPU::VRAM[2], h.bytes);
        h.valid = true;
    } else if (!active && h.valid) {
        // Software capture must see the latest blend, unless the game has
        // already cleared or replaced C (observe invalidates that case).
        memcpy(GPU::VRAM[2], edram + h.previous(), h.bytes);
        if (PSPNativeVramDirty)
            PSPNativeVramDirty(GPU::VRAM[2], h.bytes);
        h.valid = false;
    }
}

static void DrawCaptureBlend(unsigned brightness, u32 capture) {
    auto *edram = (u8 *)sceGeEdramGetAddr();
    auto *history = edram + captureHistory.previous();
    sceGuDisable(GU_ALPHA_TEST);
    sceGuDisable(GU_STENCIL_TEST);
    sceGuDisable(GU_DEPTH_TEST);
    sceGuDisable(GU_BLEND);
    sceGuPixelMask(0);
    sceGuEnable(GU_TEXTURE_2D);
    sceGuTexFilter(GU_NEAREST, GU_NEAREST);
    sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGB);
    sceGuScissor(0, 0, 256, 192);
    V *v = (V *)PSPNativeGUGetMemory(2 * sizeof(V));
    v[0] = {0, 0, 0, 0, 0};
    v[1] = {256, 192, 256, 192, 0};
    auto draw = [v](int format, const void *image) {
        sceGuTexMode(format, 0, 0, 0);
        sceGuTexImage(0, 256, 256, 256, image);
        sceGuTexFlush();
        sceGuDrawArray(GU_SPRITES, GU_TEXTURE_16BIT | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 2, nullptr, v);
    };
    sceGuDrawBufferList(GU_PSM_5551, (void *)(uintptr_t)captureHistory.next(), 256);
    sceGuClearStencil(0xff);
    sceGuClear(GU_STENCIL_BUFFER_BIT);
    sceGuClearStencil(0);
    draw(GU_PSM_5551, history);
    SetBlendAlpha(true, capture & 31, (capture >> 8) & 31);
    draw(GU_PSM_8888, edram + VRAM_ENGINE[0]);
    sceGuDisable(GU_BLEND);
    sceGuDrawBufferList(GU_PSM_8888, (void *)VRAM_ENGINE[0], 256);
    draw(GU_PSM_5551, history);
    // Master brightness affects the displayed image, never the feedback loop.
    DrawBrightness((brightness >> 14) & 3, brightness & 31);
    sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGBA);
    sceGuTexMode(GU_PSM_8888, 0, 0, 0);
    sceGuDisable(GU_TEXTURE_2D);
    captureHistory.advance();
}
#endif

// software fallback for one engine (readback of the 3D buffer only when engine A needs it)
static void RenderEngineSoft(GPU2D::Unit &u, bool need3D) {
    // A disabled sub engine or display mode 0 outputs opaque white. Capture
    // still needs the regular scanline compositor even when the screen is off.
    unsigned displayMode = (u.DispCnt >> 16) & (u.Num ? 1u : 3u);
    if (!need3D && !u.CaptureLatch && (!displayMode || (u.Num && !u.Enabled))) {
        memset(raw[u.Num], 0xff, 256 * 192 * sizeof(u32));
        sceKernelDcacheWritebackRange(raw[u.Num], 256 * 192 * sizeof(u32));
        return;
    }
    if (need3D) {
        const volatile u32 *gpu = (volatile u32 *)((u8 *)sceGeEdramGetAddr() + VRAM_3D);
        for (unsigned i = 0; i < 256 * 192; i++) {
            u32 c = gpu[sceneStride == 256 ? i
                                           : (i >> 8) * 384 + (fieldWide3D ? (((i & 255) * sceneWidth) >> 8)
                                                                           : 64 + (i & 255))];
            GPU3D::NativeFrame[i] = ((c >> 2) & 0x003f3f3fu) | alphaTo5[c >> 24];
        }
    }
    renderer.SetFramebuffer(raw[0], raw[1]);
    for (unsigned line = 0; line < 192; line++) {
        GPU::VCount = line;
#ifdef PSPOKE_FULLDEX
        for (int w = 0; w < 2; ++w) {
            const auto &rows = FullDex::windows[u.Num][w];
            if (!rows.active)
                continue;
            auto *coords = w ? u.Win1Coords : u.Win0Coords;
            coords[0] = rows.left[line];
            coords[1] = rows.right[line];
        }
#endif
#ifdef PSPOKE_SOULSILVER
        ApplyRowWindow(u, line);
#endif
        u.CheckWindows(line);
        renderer.DrawSprites(line, &u);
        renderer.DrawScanline(line, &u);
    }
    sceKernelDcacheWritebackRange(raw[u.Num], 256 * 192 * sizeof(u32));
}

extern "C" void PSPNativeRenderSetInput(unsigned keys, int touchMode, int touchDown, int tx, int ty) {
    inputKeys = keys;
    mode = touchMode;
    down = touchDown;
    x = tx;
    y = ty;
}
extern "C" unsigned PSPNativeRenderLastDrawMask() {
    return lastDraw;
}
extern "C" unsigned PSPNativeRenderFrameCount() {
    return frames;
}
extern "C" int PSPNativeRenderInit() {
    ReadDisplayConfig();
    if (initialized)
        return 0;
    frames = 0;
    displayOffset = 0;
    engineA.Reset();
    engineB.Reset();
    sceGuInit();
    sceGuStart(GU_DIRECT, list);
    sceGuDrawBuffer(GU_PSM_8888, (void *)0, 512);
    sceGuDispBuffer(480, 272, (void *)0x88000, 512);
    sceGuScissor(0, 0, 480, 272);
    sceGuEnable(GU_SCISSOR_TEST);
    sceGuFinish();
    sceGuSync(0, 0);
    sceGuDisplay(GU_TRUE);
#ifdef OPT_GE_ASYNC
    AsyncInit();
#endif
    G3SIM_MtxMode(GX_MTXMODE_TEXTURE);
    G3SIM_Identity();
    G3SIM_MtxMode(GX_MTXMODE_PROJECTION);
    G3SIM_Identity();
    G3SIM_MtxMode(GX_MTXMODE_POSITION_VECTOR);
    G3SIM_Identity();
    initialized = true;
    printf("[GU2D] GE 2D compositor active\n");
    return 0;
}
static void ClearWorld() {
    sceGuClearColor(0);
    sceGuClearDepth(65535);
    sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT | GU_STENCIL_BUFFER_BIT);
}
#ifdef PSPOKE_FULLDEX
// The leader intro locks the camera. Keep the completed field in its
// existing colour buffer while the independent BG and OBJ layers move.
static unsigned leaderWorldFrame = ~0u;
static int leaderWidth;
static bool keepLeaderWorld;
#ifdef PSPOKE_SOULSILVER
// The X menu pauses map objects. Retain the 3D target only, so both
// 2D engines continue to animate the menu and respond to input.
static unsigned pausedFieldFrame = ~0u;
extern "C" int FullDexKeepPausedField(int wide) {
    if (!keepPausedField)
        return 0;
    if (wide && FullDex::menuFrame == frames && FullDexFieldActive() && !mode)
        return 1;

    // The game can close the menu after RenderBegin reserved the old field.
    keepPausedField = false;
    ClearWorld();
    return 0;
}
#endif
// Record frame spacing without writing to the Memory Stick during the intro.
static unsigned leaderStart, leaderWait, leaderDraw, leaderPresent;
static unsigned leaderGame, leaderAudio, leaderSamples;
static struct LeagueTiming {
    unsigned frames, game, audio, draw, elapsed, peak, last, wide;
} league;
static void LeagueFrame(bool wide, unsigned draw) {
    if (FullDex::eliteActive()) {
        unsigned now = sceKernelGetSystemTimeLow();
        if (league.frames) {
            unsigned dt = now - league.last;
            league.elapsed += dt;
            if (dt > league.peak)
                league.peak = dt;
        }
        league.last = now;
        league.frames++;
        league.wide += wide;
        league.draw += draw;
    } else if (league.frames) {
        unsigned n = league.frames;
        PSPNativeMemLog("[LEAGUE] frames=%u wide=%u avg_us=%u peak_us=%u game_us=%u audio_us=%u draw_us=%u",
                        n, league.wide, n > 1 ? league.elapsed / (n - 1) : 0, league.peak, league.game / n,
                        league.audio / n, league.draw / n);
        league = {};
    }
}
extern "C" void FullDexLeaderCosts(unsigned game, unsigned audio) {
    if (FullDex::eliteActive()) {
        league.game += game;
        league.audio += audio;
    }
    if (FullDex::gymBanner()) {
        leaderGame += game;
        leaderAudio += audio;
        leaderSamples++;
    }
}
static void LeaderTiming() {
    static unsigned prev, count, total, peak, late, reused;
    if (FullDex::gymBanner() && FullDex::gymFrame == frames) {
        unsigned now = sceKernelGetSystemTimeLow();
        if (prev) {
            unsigned dt = now - prev;
            total += dt;
            count++;
            if (dt > peak)
                peak = dt;
            if (dt > 40000)
                late++;
            if (keepLeaderWorld)
                reused++;
        }
        prev = now;
    } else if (prev) {
        if (count)
            PSPNativeMemLog(
                "[GYM-PROFILE] samples=%u cells=%u backdrop=%u sync_us=%u draw_us=%u present_us=%u",
                count + 1, leaderPieces, FullDex::backdropHits, leaderWait / (count + 1),
                leaderDraw / (count + 1), leaderPresent / (count + 1));
        if (leaderSamples)
            PSPNativeMemLog("[GYM-CPU] game_including_wait_us=%u audio_us=%u", leaderGame / leaderSamples,
                            leaderAudio / leaderSamples);
        leaderSamples = leaderGame = leaderAudio = 0;
        FullDex::backdropHits = 0;
        leaderPieces = leaderWait = leaderDraw = leaderPresent = 0;
        if (count)
            PSPNativeMemLog("[GYM] frames=%u reused=%u avg_us=%u max_us=%u over40ms=%u", count, reused,
                            total / count, peak, late);
        prev = count = total = peak = late = reused = 0;
    }
}
extern "C" int FullDexKeepLeaderWorld() {
    return keepLeaderWorld || (elitePass && FullDex::eliteSaved && FullDex::eliteActive());
}
#endif
extern "C" int PSPNativeRenderBegin() {
    if (!initialized || openFrame)
        return -1;
    openFrame = true;
#ifdef PSPOKE_FULLDEX
    // RenderBegin precedes the game callbacks. Use the previous battle frame
    // to reserve overscan, and always sample the centre if the scene changes.
    battleWide3D = SingleLayout() && displayMode != 2 && FullDex::stamp + 1 == frames &&
                   (FullDex::scene == FullDex::Arena || FullDex::scene == FullDex::First ||
                    FullDex::scene == FullDex::Commands || FullDex::scene == FullDex::Moves);
    // Reuse the battle colour/depth layout. The field camera already
    // accounts for widescreen, so keep its full projection across 384 columns.
    fieldWide3D = SingleLayout() && displayMode != 2 && FullDex::stamp + 1 == frames &&
                  (FullDex::scene == FullDex::Field || FullDex::scene == FullDex::Starter);
    sceneStride = (battleWide3D || fieldWide3D) ? 384 : 256;
    // Use the DS-density widescreen grid for bilinear enlargement. This
    // gives both axes nearly identical scale factors (480/340 and 272/192).
    sceneWidth = fieldWide3D && (FullDex::scene == FullDex::Starter || displayMode == 1 || displayMode == 3 ||
                                 displayMode == 4)
                     ? FullDex::arenaWidth
                     : sceneStride;
#endif
    sceGuStart(GU_DIRECT, list);
    sceGuDrawBufferList(GU_PSM_8888, (void *)VRAM_3D, sceneStride);
    // DS vertices carry individual lighting colours. Flat shading makes the
    // two triangles of a quad disagree along their shared diagonal.
    sceGuShadeModel(GU_SMOOTH);
    sceGuDepthBuffer((void *)(sceneStride == 256 ? 0x140000 : 0x1b8000), sceneStride);
    sceGuDepthRange(0, 65535);
    sceGuOffset(2048 - sceneWidth / 2, 2048 - 96);
    sceGuViewport(2048, 2048, sceneWidth, 192);
    sceGuScissor(0, 0, sceneWidth, 192);
    sceGuEnable(GU_SCISSOR_TEST);
    sceGuEnable(GU_DEPTH_TEST);
    sceGuDepthFunc(GU_LEQUAL);
    sceGuDisable(GU_CULL_FACE);
    sceGuDisable(GU_BLEND);
    sceGuDisable(GU_TEXTURE_2D);
    sceGuEnable(GU_ALPHA_TEST);
    sceGuAlphaFunc(GU_GREATER, 0, 0xff); // Reject invisible texels before depth/stencil writes.
    sceGuEnable(GU_STENCIL_TEST);
    sceGuStencilFunc(GU_ALWAYS, 255, 255);
    sceGuStencilOp(GU_KEEP, GU_KEEP, GU_REPLACE);
    sceGuClearStencil(0);
#ifdef PSPOKE_FULLDEX
    keepLeaderWorld = fieldWide3D && !mode && leaderWidth == sceneWidth && leaderWorldFrame == frames - 1 &&
                      FullDex::gymFrame == frames - 1 && FullDex::gymState >= 5 && FullDex::gymState < 15;
    FullDex::reuseGymWorld = keepLeaderWorld;
    bool retainWorld = keepLeaderWorld;
#ifdef PSPOKE_SOULSILVER
    keepPausedField = frames && pausedFieldFrame + 1 == frames && fieldWide3D && !mode &&
                      leaderWidth == sceneWidth && !(reg32(0x64) & 0x80000000u);
    retainWorld |= keepPausedField;
#endif
    if (!retainWorld)
#endif
        ClearWorld();
    G3SIM_DrawCleanUp();
    return 0;
}
// Defined by the application (osk.c); weak so this library still links into
// builds that do not carry the keyboard bypass.
extern "C" void PSPNativeOskFrameHook(void) __attribute__((weak));
extern "C" int PSPNativeOskIsActive(void) __attribute__((weak));

#ifdef OPT_GE_ASYNC
/* ---- OPT_GE_ASYNC: pipelined 2D/display pass --------------------------------------------
   Frame N's 2D compositor list is built on its own list buffer (list2D) and handed to the GE
   without sceGuSync; the CPU returns to the game while the GE draws. A flip thread publishes
   the display buffer (and draws the fps overlay into it) once the GE FINISH callback count
   shows that list completed. Frame N+1's Present syncs the whole queue for its 3D list, which
   by queue order includes 2D(N): if the thread has not flipped yet, the main thread flips
   (fallback, counted). Everything the 2D list reads from CPU memory (list2D, atlases, the
   atlas fallback page, CLUT arrays, raw[] soft engines) is written only inside Present after
   that sync, so no GE-visible memory changes while the list may still execute.
   OSK frames and Present(true) keep the original synchronous path. */
static unsigned __attribute__((aligned(16))) list2D[262144];
unsigned asFenceUs = 0;
static bool asyncOn = false;
static SceUID flipEvt = -1, flipLock = -1, flipThread = -1;
static volatile int flipQuit = 0;
static struct {
    bool valid;
    unsigned target, offset, queuedUs;
    char text[128];
} pend;
static unsigned flipVcount = 0;
// stats (written under flipLock by both threads, or by main only)
static unsigned asAsync, asSync, asFlipThread, asFlipMain, asGuard, asGuardUs, asLockUs, asLatSum, asLatMax,
    asList2DHigh, asLateMax, asFinishCbs;
static void GeFinishCallback(int) {
    geFinishDone++;
    if (flipEvt >= 0)
        sceKernelSetEventFlag(flipEvt, 1);
}
static void DrawOverlayText(unsigned offset, const char *text) {
    if (!text[0])
        return;
    if (!overlayInit) {
        pspDebugScreenInitEx((void *)0x44000000, PSP_DISPLAY_PIXEL_FORMAT_8888, 0);
        overlayInit = true;
    }
    pspDebugScreenSetOffset(offset);
    pspDebugScreenSetXY(67 - (int)strlen(text), 33);
    pspDebugScreenSetTextColor(0xFF00FF00);
    pspDebugScreenSetBackColor(0xFF000000);
    pspDebugScreenPrintf("%s", text);
}
// Caller holds flipLock and has established that the GE finished pend's list.
static void DoFlipLocked(bool byThread) {
    DrawOverlayText(pend.offset, pend.text);
    sceDisplaySetFrameBuf((void *)((u8 *)sceGeEdramGetAddr() + pend.offset), 512,
                          PSP_DISPLAY_PIXEL_FORMAT_8888, PSP_DISPLAY_SETBUF_NEXTFRAME);
    flipVcount = sceDisplayGetVcount();
    pend.valid = false;
    unsigned lat = sceKernelGetSystemTimeLow() - pend.queuedUs;
    asLatSum += lat;
    if (lat > asLatMax)
        asLatMax = lat;
    if (byThread)
        asFlipThread++;
    else
        asFlipMain++;
}
static int FlipThread(SceSize, void *) {
    for (;;) {
        u32 bits = 0;
        sceKernelWaitEventFlag(flipEvt, 1, PSP_EVENT_WAITOR | PSP_EVENT_WAITCLEAR, &bits, nullptr);
        if (flipQuit)
            break;
        sceKernelWaitSema(flipLock, 1, nullptr);
        if (pend.valid && geFinishDone >= pend.target)
            DoFlipLocked(true);
        sceKernelSignalSema(flipLock, 1);
    }
    return 0;
}
static void AsyncInit() {
    flipLock = sceKernelCreateSema("geflip_lock", 0, 1, 1, nullptr);
    flipEvt = sceKernelCreateEventFlag("geflip_evt", 0, 0, nullptr);
    if (flipLock >= 0 && flipEvt >= 0)
        flipThread = sceKernelCreateThread("geflip", FlipThread, 0x14, 0x4000, 0, nullptr);
    if (flipLock < 0 || flipEvt < 0 || flipThread < 0 || sceKernelStartThread(flipThread, 0, nullptr) < 0) {
        PSPNativeMemLog("[GEASYNC] init FAILED lock=%08x evt=%08x thread=%08x; synchronous presentation",
                        (unsigned)flipLock, (unsigned)flipEvt, (unsigned)flipThread);
        return;
    }
    geFinishSent = 0;
    geFinishDone = 0;
    sceGuSetCallback(GU_CALLBACK_FINISH, GeFinishCallback);
    asyncOn = true;
    PSPNativeMemLog("[GEASYNC] enabled (flip thread 0x14, list2D %u KB)", (unsigned)(sizeof(list2D) / 1024));
}
// Main thread, only right after a full sceGuSync: the GE is idle, so any pending list is done.
static void AsyncSettle() {
    if (!asyncOn)
        return;
    unsigned t = sceKernelGetSystemTimeLow();
    sceKernelWaitSema(flipLock, 1, nullptr);
    asLockUs += sceKernelGetSystemTimeLow() - t;
    {
        unsigned late = geFinishSent - geFinishDone;
        if (late > asLateMax)
            asLateMax = late;
    }
    if (pend.valid)
        DoFlipLocked(false);
    sceKernelSignalSema(flipLock, 1);
}
#ifdef OPT_GE_ASYNC_VERIFY
/* TEST ONLY: hash every CPU buffer the queued 2D list can read, at queue time and again at the
   next sync point; any difference means GE-visible memory changed while the GE could read it. */
static unsigned verifyHash, verifyUsed, verifyChecks, verifyMismatch;
static bool verifyArmed;
static inline unsigned HashBytes(unsigned h, const u8 *p, unsigned n) {
    for (unsigned i = 0; i < n; i++)
        h = (h ^ p[i]) * 16777619u;
    return h;
}
static unsigned AsyncResourceHash(unsigned used) {
    unsigned h = HashBytes(2166136261u, (const u8 *)list2D, used);
    for (auto &e : bgAtlas)
        for (auto &a : e)
            if (a.data)
                h = HashBytes(h ^ 1, a.data, a.capacity);
    for (auto &e : objAtlas4)
        for (auto &a : e)
            if (a.data)
                h = HashBytes(h ^ 2, a.data, a.capacity);
    for (auto &e : objAtlas8)
        for (auto &a : e)
            if (a.data)
                h = HashBytes(h ^ 3, a.data, a.capacity);
    h = HashBytes(h, atlasFallback, sizeof(atlasFallback));
    h = HashBytes(h, (const u8 *)clutBG4, sizeof(clutBG4));
    h = HashBytes(h, (const u8 *)clutBG8, sizeof(clutBG8));
    h = HashBytes(h, (const u8 *)clutOBJ4, sizeof(clutOBJ4));
    h = HashBytes(h, (const u8 *)clutOBJ8, sizeof(clutOBJ8));
    h = HashBytes(h, (const u8 *)raw, sizeof(raw));
    return h;
}
#endif
static void AsyncLogWindow() {
    sceKernelWaitSema(flipLock, 1, nullptr);
    unsigned n = asAsync + asSync;
#ifdef PSP_NATIVE_DEV
    PSPNativeMemLog("[GEASYNC] presents=%u async=%u sync_osk=%u flip_thread=%u flip_main=%u "
                    "flip_lat_avg_us=%u flip_lat_max_us=%u ",
                    n, asAsync, asSync, asFlipThread, asFlipMain,
                    (asFlipThread + asFlipMain) ? asLatSum / (asFlipThread + asFlipMain) : 0, asLatMax);
    PSPNativeMemLog("[GEASYNC] vblank_guard=%u guard_us=%u lock_us=%u fence_wait_us=%u sync_err=%u "
                    "finish_sent=%u finish_cb=%u late_max=%u list2d_high=%u list_high=%u",
                    asGuard, asGuardUs, asLockUs, asFenceUs, asSyncErr, geFinishSent, (unsigned)geFinishDone,
                    asLateMax, asList2DHigh, highWater);
    {
        PSPNativeMemLog("[GEASYNC] deferred_free_high=%u", G3ListPendingFreeHigh());
    }
#else
    (void)n;
#endif

    asAsync = asSync = asFlipThread = asFlipMain = asGuard = asGuardUs = asLockUs = asLatSum = asLatMax =
        asLateMax = 0;
    asFenceUs = 0;
    sceKernelSignalSema(flipLock, 1);
}
#endif
extern "C" void G3SIM_FlushDeferred();
extern "C" void FullDexResolveGymFog();
// The firmware draws into the current GE target. Always select the hidden
// buffer before updating it, then wait for scanout to switch before reuse.
static void PresentKeyboard() {
    auto *vram = (u8 *)sceGeEdramGetAddr();
    void *front = nullptr;
    int stride, format;
    if (sceDisplayGetFrameBuf(&front, &stride, &format, PSP_DISPLAY_SETBUF_IMMEDIATE) == 0 &&
        front == vram + displayOffset)
        sceDisplayWaitVblankStart();

    // Platinum ticks at 30 Hz. Give the utility one update per LCD refresh.
    for (int tick = 0; tick < 2; ++tick) {
        sceGuStart(GU_DIRECT, list);
        sceGuDrawBufferList(GU_PSM_8888, (void *)(uintptr_t)displayOffset, 512);
        sceGuOffset(2048 - 240, 2048 - 136);
        sceGuViewport(2048, 2048, 480, 272);
        sceGuScissor(0, 0, 480, 272);
        sceGuEnable(GU_SCISSOR_TEST);
        sceGuPixelMask(0);
        sceGuClearColor(0xff000000);
        sceGuClearStencil(0);
        sceGuClear(GU_COLOR_BUFFER_BIT | GU_STENCIL_BUFFER_BIT);
        GuFinishCounted();
        sceGuSync(0, 0);
        PSPNativeOskFrameHook();
        sceGuSync(0, 0);
        sceDisplaySetFrameBuf(vram + displayOffset, 512, PSP_DISPLAY_PIXEL_FORMAT_8888,
                              PSP_DISPLAY_SETBUF_NEXTFRAME);
        sceDisplayWaitVblankStart();
        displayOffset ^= 0x88000;
    }
}

#if defined(PSP_NATIVE_DEV) && defined(PSPOKE_FULLDEX) && !defined(PSPOKE_SOULSILVER)
static unsigned lastGeWait;
extern "C" unsigned FullDexLastGeWait() { return lastGeWait; }
extern "C" int FullDexSpearActive() { return spearPillarFrame == frames - 1; }
#endif
#if defined(PSPOKE_FULLDEX) && !defined(PSPOKE_SOULSILVER)
// Scene markers only collect timing data. Cache eligibility is shared by both games.
extern "C" void FullDexSpearDrawPhase(int state) {
#if defined(PSP_NATIVE_DEV) && !defined(PSP_NATIVE_LIST_CACHE_VERIFY)
    if (state < 0)
        return;
    const bool measure = state == 3 || (state >= 12 && state <= 19);
    static unsigned start, count, lastFrame;
    static int previous = -1;
    extern unsigned lightingMatches, lightingMisses;
    if (count && lastFrame + 1 != frames)
        count = 0;
    if (count && previous != state) {
        unsigned elapsed = sceKernelGetSystemTimeLow() - start;
        PSPNativeMemLog("[%s] state=%d end=%u frames=%u elapsed_us=%u fps=%.2f matches=%u rejected=%u",
                        previous == 3 ? "TILT" : "GIRATINA", previous, frames, count, elapsed,
                        elapsed ? count * 1000000.0 / elapsed : 0.0, lightingMatches, lightingMisses);
        count = 0;
    }
    if (measure) {
        if (!count) {
            start = sceKernelGetSystemTimeLow();
            lightingMatches = lightingMisses = 0;
        }
        previous = state;
        lastFrame = frames;
        ++count;
    }
#endif
}
#endif
static int Present(bool waitForVblank) {
    if (!openFrame)
        return -1;
    G3SIM_FlushArray();
#if defined(PSPOKE_FULLDEX)
    extern bool captureCoverage;
    const unsigned lcdc = (PSPNative_GfxRegisters[0x242] & 0x87) == 0x80 ? 4 : 0;
    captureCoverage = sceneStride == 256 && CaptureBlendSupported(reg32(0), reg32(0x64), lcdc);
#endif
    G3SIM_FlushDeferred();
#if defined(PSPOKE_FULLDEX)
    const unsigned syncBefore = geSync3DUs;
#endif
#ifdef PSPOKE_FULLDEX
    leaderStart = sceKernelGetSystemTimeLow();
    LeaderTiming();
    if (!keepLeaderWorld)
        FullDexResolveGymFog();
#endif
    if (frames % 300 == 0)
        printf("[GU-LIST] frame=%u high_water=%u capacity=%u\n", frames, highWater, (unsigned)sizeof(list));
    GuFinishCounted();
    segmentOffset = 0;
    openFrame = false;
    auto finishScene = [&]() {
        GeSyncTimed(geSync3DUs);
#if defined(PSPOKE_FULLDEX)
        extern void FinishDisplayCapture(unsigned);
#if defined(PSP_NATIVE_DEV) && !defined(PSPOKE_SOULSILVER)
        lastGeWait = geSync3DUs - syncBefore;
#endif
        FinishDisplayCapture(geSync3DUs - syncBefore);
        captureCoverage = false;
#endif
        PSPNativeG3TexturesComplete();
        G3ListPendingFreeDrain();
#ifdef OPT_GE_ASYNC
        AsyncSettle();
#ifdef OPT_GE_ASYNC_VERIFY
        if (verifyArmed) {
            verifyArmed = false;
            verifyChecks++;
            unsigned h = AsyncResourceHash(verifyUsed);
            if (h != verifyHash) {
                verifyMismatch++;
                printf("[GEASYNC-VERIFY] MISMATCH frame=%u\n", frames);
            }
            if (verifyChecks % 300 == 0)
                printf("[GEASYNC-VERIFY] checks=%u mismatches=%u\n", verifyChecks, verifyMismatch);
        }
#endif
#endif
    };
    const bool keyboard = PSPNativeOskIsActive && PSPNativeOskFrameHook && PSPNativeOskIsActive();
    // Field register binding and window snapshots only touch CPU memory. Let
    // the GE finish the city while preparing them, then fence before any
    // readback, atlas reuse or second list. Keep capture and OSK synchronous.
#if defined(PSPOKE_SOULSILVER) && defined(PSPOKE_FULLDEX)
    const bool overlap = fieldWide3D && FullDexFieldActive() && !mode && !keyboard &&
                         !(reg32(0x64) & 0x80000000u);
#else
    constexpr bool overlap = false;
#endif
    if (!overlap)
        finishScene();
    unsigned t0 = sceKernelGetSystemTimeLow();
#ifdef PSPOKE_FULLDEX
    if (FullDex::gymBanner())
        leaderWait += t0 - leaderStart;
#endif
    if (keyboard) {
        PresentKeyboard();
        ++frames;
        return 0;
    }
    unsigned power = reg16(0x304), a = reg32(0);
    /* Display capture (DISPCAPCNT bit 31): Platinum's motion blur (the Spear Pillar summoning, some encounter
       effects) shows VRAM directly and captures a blend of the composed screen and the previous frame back
       into it every frame. Use the software compositor except for the supported display blend. */
#ifdef PSPOKE_FULLDEX
    elitePass = FullDex::eliteActive() && SingleLayout() && !mode && displayMode != 2 && (power & 0x8000);
    if (elitePass && FullDex::eliteState <= 3 && (reg32(0x64) & 0x80000000u))
        *(volatile u32 *)(PSPNative_GfxRegisters + 0x64) = reg32(0x64) & ~0x80000000u;
#endif
#ifdef PSPOKE_SOULSILVER
    // Preserve HBlank window effects before choosing a capture path.
    const int snapshot = SSNativeCaptureWindowRows(windowRows);
    if (snapshot < 0) {
        if (overlap)
            finishScene();
        return -3;
    }
    rowWindows = snapshot;
    // Only the VRAM-C feedback display consumes this blend. Single-shot
    // captures on the normal display keep the existing SoulSilver path.
    const u32 requested = reg32(0x64);
    const unsigned banks = (PSPNative_GfxRegisters[0x242] & 0x87) == 0x80 ? 4 : 0;
    const u32 capcnt = sceneStride == 256 && !rowWindows && CaptureBlendSupported(a, requested, banks)
                           ? requested : 0;
#else
    const u32 capcnt = reg32(0x64);
    if (((a >> 16) & 3) == 3)
        return -2;
#endif
    const bool capture = (capcnt & 0x80000000u) != 0;

    bool drawSub = true;
#ifdef PSPOKE_FULLDEX
    drawSub = !elitePass && (FullDex::bootPair || !(SingleLayout() && !mode && displayMode != 2 &&
                                                    (power & 0x8000) && FullDex::Canvas::topOnly()));
#endif
    // The naming screen puts the keyboard on engine A, even in touch mode.
    if (namingActive && SingleLayout())
        drawSub = false;
    mapMemory(a, drawSub);
    engineA.Enabled = (power & 2) != 0;
    engineB.Enabled = (power & 512) != 0;
    bindRegisters(engineA, 0);
    bindRegisters(engineB, 0x1000);
    engineA.Write32(0x64, capcnt);
#ifdef PSPOKE_FULLDEX
    if (elitePass)
        engineA.DispCnt &= ~0x800u; // BG3 comes from the saved PSP frame.
    // Slice the combined field once, without the DS per-line clipping window.
    if (FullDex::sliceHeight)
        engineA.DispCnt &= ~0x6000u;
#endif
#ifdef PSPOKE_SOULSILVER
    bool saveField = ssTransition.update(frames, a, requested, PSPNative_GfxRegisters[0x242],
        engineA.BGCnt[3], engineA.BGRotA[1] == 256 && engineA.BGRotD[1] == 256 &&
        !engineA.BGRotB[1] && !engineA.BGRotC[1] && !engineA.BGXRef[1] && !engineA.BGYRef[1]);
#endif
    FrameStart(engineA);
    FrameStart(engineB);
    AdvanceAtlasFrame();
    memset(packedObj, 0, sizeof packedObj);
    if (overlap)
        finishScene();
    bindUs = sceKernelGetSystemTimeLow() - t0;
    unsigned t1 = sceKernelGetSystemTimeLow();
    bool ge[2];
    const void *texsrc[2];
    int texfmt[2];
    GPU2D::Unit *units[2] = {&engineA, &engineB};
    // software engines first (they may need the 3D readback and run on the CPU)
    int engines = 2;
#ifdef PSPOKE_FULLDEX
    // Engine A still owns capture and the 3D scene. Keep register updates
    // for both screens, but omit B's tile conversion and draws when hidden.
    if (!drawSub) {
        engines = 1;
        ge[1] = false;
        texsrc[1] = nullptr;
        texfmt[1] = GU_PSM_8888;
    }
#endif
#ifdef PSPOKE_FULLDEX
    if (firstKeyboardFrame)
        PSPKeyboardTrace("first software draw");
    // Keep the two setup frames on the tested software path. Use the
    // regular tile and sprite renderer once both resource loads have run.
    const bool forceSoft = namingActive && (softwareKeyboard || keyboardFrames < 2);
#else
    constexpr bool forceSoft = false;
#endif
    bool captureBlend = false;
#if defined(PSP_NATIVE_DEV) && defined(PSPOKE_FULLDEX) && !defined(PSPOKE_SOULSILVER)
    const bool sampleCapture = capture && spearPillarFrame == frames;
    const unsigned captureStart = sampleCapture ? sceKernelGetSystemTimeLow() : 0;
#endif
#if defined(PSPOKE_FULLDEX) && !defined(PSPOKE_SOFT_SPEAR_BLUR)
    captureBlend = !forceSoft && !elitePass && engineA.Enabled && sceneStride == 256 &&
                CaptureBlendSupported(engineA.DispCnt, capcnt, GPU::VRAMMap_LCDC) &&
                CaptureAdapter::layoutAllowsCapture() &&
                EngineSupported(engineA, true);
#if defined(PSPOKE_SOULSILVER) && defined(PSP_NATIVE_DEV)
    if (captureBlend && !captureHistory.valid)
        PSPNativeMemLog("[SS-CAPTURE] EDRAM frame=%u display=%08x capture=%08x", frames, a, capcnt);
#endif
    PrepareCaptureHistory(captureBlend);
#endif
    for (int e = 0; e < engines; e++) {
        GPU2D::Unit &u = *units[e];
        ge[e] = (e == 0 && captureBlend) ||
                (!forceSoft && u.Enabled && EngineSupported(u) && !(e == 0 && capture));
        if (!ge[e]) {
            RenderEngineSoft(u, (e == 0 && (u.DispCnt & 8) && ((u.DispCnt >> 16) & 3) == 1) ||
                                    (e == 0 && capture));
            statFallback[e]++;
            if (e == 0 && capture) { // the hardware clears the enable bit when the frame has been captured;
                                     // the bank's contents changed
                *(volatile u32 *)(PSPNative_GfxRegisters + 0x64) = capcnt & ~0x80000000u;
                if (PSPNativeVramDirty)
                    PSPNativeVramDirty(s_HW_LCDC_VRAM + ((capcnt >> 16) & 3) * 0x20000, 0x20000);
            }
            texsrc[e] = raw[e];
            texfmt[e] = GU_PSM_8888;
        } else {
            statGe[e]++;
            texsrc[e] = (u8 *)sceGeEdramGetAddr() + VRAM_ENGINE[e];
            texfmt[e] = GU_PSM_8888;
        }
    }
#ifdef PSPOKE_FULLDEX
    if (namingActive) {
        if (keyboardFrames == 2)
            PSPKeyboardTrace(ge[0] ? "hardware rendering" : "software rendering");
        const unsigned now = sceKernelGetSystemTimeLow();
        if (keyboardFrames >= 3) {
            const unsigned dt = now - keyboardLast;
            keyboardElapsed += dt;
            if (dt > keyboardPeak)
                keyboardPeak = dt;
        }
        keyboardLast = now;
        ++keyboardFrames;
        if (ge[0])
            ++keyboardGE;
    }
    if (firstKeyboardFrame) {
        PSPKeyboardTrace("first software draw complete");
        firstKeyboardFrame = false;
    }
#endif
#ifdef OPT_GE_ASYNC
    // The blur list references only GE-owned history, never the game's VRAM C.
    const bool useAsync = asyncOn && !waitForVblank;
    if (useAsync) {
        // The buffer about to be drawn was on screen until the last flip took effect: never let the
        // GE write it before a vblank has passed since that flip (only triggers on very short frames).
        if (sceDisplayGetVcount() == flipVcount) {
            unsigned tg = sceKernelGetSystemTimeLow();
            sceDisplayWaitVblankStart();
            asGuard++;
            asGuardUs += sceKernelGetSystemTimeLow() - tg;
        }
        sceGuStart(GU_DIRECT, list2D);
    } else
        sceGuStart(GU_DIRECT, list);
#else
    sceGuStart(GU_DIRECT, list);
#endif
#ifdef PSPOKE_SOULSILVER
    if (saveField) {
        // BG0 is the only enabled background at this capture. The field
        // camera is centred in the wider render target.
        sceGuCopyImage(GU_PSM_8888, (sceneWidth - 256) / 2, 0, 256, 192, sceneStride,
                       (u8 *)sceGeEdramGetAddr() + VRAM_3D, 0, 0, 256, FullDex::gymBackdrop);
        sceGuTexSync();
        FullDex::backdropFrame = ~0u;
        *(volatile u32 *)(PSPNative_GfxRegisters + 0x64) = requested & ~0x80000000u;
    }
#endif
    bool separateHud = false;
#ifdef PSPOKE_FULLDEX
    FullDex::hmSprites = nullptr;
    FullDex::flashMask = nullptr;
    FullDex::banner = nullptr;
    FullDex::gymDim = 0;
    FullDex::levelCard = nullptr;
    FullDex::hud = nullptr;
    FullDex::world = nullptr;
#ifdef PSPOKE_SOULSILVER
    fieldWipeActive = false;
#endif
    FullDex::sides = nullptr;
    FullDex::arenaImage = nullptr;
    separateHud =
        SingleLayout() && !mode && displayMode != 2 && (power & 0x8000) &&
        (FullDex::battlePanel() || FullDex::starterActive()) &&
        (((engineA.BlendCnt >> 6) & 3) < 2 || (FullDex::scene == FullDex::Arena && !FullDex::levelPanel()));
#endif
#ifdef PSPOKE_FULLDEX
    ballFirst = -1;
    if (!elitePass && ge[0] && fieldWide3D && FullDexFieldActive() && !mode && (power & 0x8000) &&
        (engineA.DispCnt & 0x1010) == 0x1010)
        FindTrainerBall((const u16 *)GPU::OAM, FullDex::sliceHeight == 96);
#endif
#ifdef PSPOKE_FULLDEX
    if (!elitePass || !ge[0])
        FullDex::eliteSaved = false;
#endif
#if defined(PSPOKE_FULLDEX)
    if (captureBlend) {
        const auto brightness = engineA.MasterBrightness;
        engineA.MasterBrightness = 0;
        RenderEngineGE(engineA, false);
        engineA.MasterBrightness = brightness;
        DrawCaptureBlend(brightness, capcnt);
        *(volatile u32 *)(PSPNative_GfxRegisters + 0x64) = capcnt & ~0x80000000u;
    } else
#endif
    if (ge[0])
        RenderEngineGE(engineA, separateHud);
#ifdef PSPOKE_FULLDEX
    leaderWorldFrame = FullDex::banner && FullDex::world && fieldWide3D && !capture ? frames : ~0u;
#ifdef PSPOKE_SOULSILVER
    const bool paused = FullDex::menuFrame == frames && FullDex::world && fieldWide3D && !mode &&
                        !(requested & 0x80000000u) && !FullDex::banner && !FullDex::hmSprites;
    pausedFieldFrame = paused ? frames : ~0u;
    FullDex::reuseMenuWorld = paused && keepPausedField;
#ifdef PSP_NATIVE_DEV
    // The 600-frame PERF window can mix menu time with map loads.
    static unsigned menuStart, menuSamples, reused;
    if (paused) {
        if (!menuSamples)
            menuStart = sceKernelGetSystemTimeLow();
        ++menuSamples;
        reused += keepPausedField;
    } else if (menuSamples) {
        unsigned elapsed = sceKernelGetSystemTimeLow() - menuStart;
        PSPNativeMemLog("[SS-PAUSE] frames=%u reused=%u fps=%.2f", menuSamples, reused,
                        elapsed ? menuSamples * 1000000.0 / elapsed : 0.0);
        menuSamples = reused = 0;
    }
#endif
#endif
    leaderWidth = sceneWidth;
    if (!FullDex::levelCard)
#endif
        if (ge[1])
            RenderEngineGE(engineB, false);
#ifdef PSPOKE_FULLDEX
    const bool registration = FullDex::stamp == frames && FullDex::scene == FullDex::Registration &&
                              SingleLayout() && !mode && displayMode != 2 && !FullDex::bootPair;
    if (registration || FullDex::sides) {
        // Both engines have consumed the 3D image. Reuse its EDRAM for the
        // joined arena without touching the HUD, message box or engine B.
        static_assert(VRAM_3D + FullDex::arenaStride * 192 * 4 <= VRAM_ENGINE[0]);
        static_assert(VRAM_3D + FullDex::registrationStride * 193 * 4 <= VRAM_ENGINE[0]);
        FullDex::arenaImage = (u8 *)sceGeEdramGetAddr() + VRAM_3D;
        const int stride = registration ? FullDex::registrationStride : FullDex::arenaStride;
        sceGuDrawBufferList(GU_PSM_8888, (void *)VRAM_3D, stride);
        sceGuScissor(0, 0, stride, registration ? 193 : 144);
        sceGuDisable(GU_DEPTH_TEST);
        sceGuDisable(GU_STENCIL_TEST);
        sceGuDisable(GU_ALPHA_TEST);
        sceGuDisable(GU_BLEND);
        sceGuPixelMask(0);
        sceGuEnable(GU_TEXTURE_2D);
        sceGuTexMode(GU_PSM_8888, 0, 0, 0);
        sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGBA);
        sceGuTexFlush();
        if (registration)
            FullDex::Canvas{texsrc[(power & 0x8000) ? 0 : 1], nullptr, GU_NEAREST}.joinRegistration();
        else
            FullDex::Canvas{texsrc[0], texsrc[1], GU_NEAREST}.joinArena();
        sceGuTexFlush();
    }
#endif
    drawUs = sceKernelGetSystemTimeLow() - t1;
#if defined(PSP_NATIVE_DEV) && defined(PSPOKE_FULLDEX) && !defined(PSPOKE_SOULSILVER)
    // CPU preparation only. Compare both GE wait counters and total FPS.
    if (sampleCapture) {
        static unsigned samples[2], elapsed[2], waits[2][4], peak[2], peakAt[2];
        unsigned path = 0;
        static unsigned asyncSamples[2];
        if (captureBlend)
            path = 1;
#ifdef OPT_GE_ASYNC
        asyncSamples[path] += useAsync;
#endif
        elapsed[path] += sceKernelGetSystemTimeLow() - captureStart;
        waits[path][samples[path] / 30] += lastGeWait;
        if (lastGeWait > peak[path]) {
            peak[path] = lastGeWait;
            peakAt[path] = frames;
        }
        if (++samples[path] == 120) {
            extern unsigned spearPasses, spearBatches, spearReducedFrames;
            PSPNativeMemLog("[SPEAR] frame=%u path=%s cap=%08x display=%08x prep_us=%u async=%u samples=120 "
                            "stencil_passes=%u original_passes=%u reduced_frames=%u "
                            "ge_us_per_30=%u/%u/%u/%u peak_ge_us=%u peak_frame=%u",
                            frames, captureBlend ? "EDRAM" : "soft", capcnt, engineA.DispCnt,
                            elapsed[path] / 120, asyncSamples[path], spearPasses, spearBatches * 8,
                            spearReducedFrames, waits[path][0] / 30, waits[path][1] / 30,
                            waits[path][2] / 30, waits[path][3] / 30, peak[path], peakAt[path]);
            for (auto &w : waits[path])
                w = 0;
            peak[path] = peakAt[path] = 0;
            spearReducedFrames = 0;
            spearPasses = spearBatches = 0;
            asyncSamples[path] = 0;
            samples[path] = elapsed[path] = 0;
        }
    }
#endif
#ifdef PSPOKE_FULLDEX
    LeagueFrame(elitePass && ge[0], drawUs);
#endif
    unsigned t2 = sceKernelGetSystemTimeLow();
    lastDraw = 3;
    // present both panels
    sceGuDrawBufferList(GU_PSM_8888, (void *)(uintptr_t)displayOffset, 512);
    sceGuOffset(2048 - 240, 2048 - 136);
    sceGuViewport(2048, 2048, 480, 272);
    sceGuScissor(0, 0, 480, 272);
    sceGuDisable(GU_DEPTH_TEST);
    sceGuDisable(GU_CULL_FACE);
    sceGuDisable(GU_BLEND);
    sceGuDisable(GU_ALPHA_TEST);
    sceGuDisable(GU_STENCIL_TEST);
#ifdef PSPOKE_FULLDEX
    sceGuClearColor(0xff000000); // match the black bars to the end of a fade
#else
    sceGuClearColor(0xff101010);
#endif
    sceGuClear(GU_COLOR_BUFFER_BIT);
    sceGuEnable(GU_TEXTURE_2D);
    sceGuTexMode(GU_PSM_8888, 0, 0, 0);
    sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGBA);
    sceGuTexWrap(GU_CLAMP, GU_CLAMP);
    /* Layout (user request): big crisp main screen on the left, small touch screen on
       the right. Main is upscaled with nearest (user prefers crisp pixels); the touch
       panel is downscaled to about half, where nearest would drop pixels, so linear. */
    /* In stylus mode the touch screen is what the player is working on, so the two
       panels swap places: touch screen gets the big left slot, main screen the small one. */
    const bool single = SingleLayout();
    const bool swap = namingActive ? !(power & 0x8000) : mode != 0;
    const bool integer = displayMode == 2;
    const int bigFilter = (displayMode == 1 || displayMode == 4) ? GU_LINEAR : GU_NEAREST;
    bool pairedOverlay = false;
#ifdef PSPOKE_FULLDEX
    // Keep the stylus on the right screen of paired overlays.
    pairedOverlay = single && FullDex::stamp == frames &&
                    (FullDex::scene == FullDex::FieldChoice || FullDex::scene == FullDex::Gear);
    const bool guide = namingActive && single && !integer && displayMode != 3;
    if (guide) {
        // Immutable after construction so the asynchronous GE can finish
        // reading one guide while the player toggles the analog pointer.
        alignas(64) static NamingGuide::Guide guides[2];
        auto &g = guides[mode != 0];
        if (!g.count) {
            g.build(mode != 0);
            sceKernelDcacheWritebackRange(g.v, sizeof(g.v));
        }
        sceGuDisable(GU_TEXTURE_2D);
        sceGuDrawArray(GU_SPRITES, GU_COLOR_8888 | GU_VERTEX_16BIT | GU_TRANSFORM_2D, g.count, nullptr, g.v);
        sceGuEnable(GU_TEXTURE_2D);
        DrawBrightness((engineA.MasterBrightness >> 14) & 3, engineA.MasterBrightness & 31, 480, 272);
    }
    const short panelW = guide ? NamingGuide::width : MAIN_W;
#else
    constexpr short panelW = MAIN_W;
#endif
    const short bigW = integer ? 256 : panelW, bigH = integer ? 192 : MAIN_H;
    const short bigX = ((single ? 480 : MAIN_W) - bigW) / 2, bigY = (MAIN_H - bigH) / 2;
    const short smallX = SUB_X, smallY = SUB_Y, smallW = SUB_W, smallH = SUB_H;
#ifdef PSPOKE_FULLDEX
    if (elitePass && ge[0]) {
        sceGuTexFlush();
        sceGuTexFilter(bigFilter, bigFilter);
        FullDex::banner = (u8 *)sceGeEdramGetAddr() + FullDex::fieldOverlay;
        FullDex::Canvas{texsrc[0], nullptr, bigFilter, displayMode == 3}.crop(FullDex::banner, 0, 0, 340, 192,
                                                                              0, 0, 480, 272);
        FullDex::banner = nullptr;
        DrawBrightness((engineA.MasterBrightness >> 14) & 3, engineA.MasterBrightness & 31, 480, 272);
    } else if (FullDex::bootPair || pairedOverlay) {
        // POWCNT1 selects which engine supplies the physical top screen.
        const unsigned top = (power & 0x8000) ? 0 : 1;
        FullDex::Canvas{texsrc[top], texsrc[1 - top], GU_LINEAR}.drawPair();
    } else if (single && !mode && !integer && !namingActive) {
        const unsigned top = (power & 0x8000) ? 0 : 1;
        if (displayMode == 3)
            sceGuScissor(70, 40, 340, 192);
        FullDex::Canvas{texsrc[top], texsrc[1 - top], bigFilter, displayMode == 3,
                        (unsigned)units[top]->MasterBrightness}
            .draw();
#ifdef PSPOKE_SOULSILVER
        if (fieldWipeActive)
            DrawFieldWipe();
#endif
        // Apply only the brightness requested by the game, including the grass flash.
        if (ge[0] && separateHud && FullDex::scene == FullDex::Arena && (engineA.BlendCnt & 63) &&
            (engineA.BlendCnt & 128))
            DrawBrightness((engineA.BlendCnt & 64) ? 2 : 1, engineA.EVY, 480, 272);
        if (FullDex::world || (ge[0] && separateHud))
            DrawBrightness((engineA.MasterBrightness >> 14) & 3, engineA.MasterBrightness & 31, 480, 272);
        if (displayMode == 3)
            sceGuScissor(0, 0, 480, 272);
    } else
#endif
        for (unsigned screen = 0; screen < 2; screen++) {
            unsigned e = (power & 0x8000) ? screen : 1 - screen;
            const bool big = (screen == 1) == swap;
            if (single && !big)
                continue;
            sceGuTexFilter(big ? bigFilter : GU_LINEAR, big ? bigFilter : GU_LINEAR);
            sceGuTexImage(0, 256, 256, 256, texsrc[e]);
            V *v = (V *)PSPNativeGUGetMemory(2 * sizeof(V));
            short px = big ? bigX : smallX, py = big ? bigY : smallY, pw = big ? bigW : smallW,
                  ph = big ? bigH : smallH;
            v[0] = {0, 0, px, py, 0};
            v[1] = {256, 192, short(px + pw), short(py + ph), 0};
            sceGuDrawArray(GU_SPRITES, GU_TEXTURE_16BIT | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 2, 0, v);
        }
    if (mode) {
        struct C {
            u32 color;
            short x, y, z;
        };
        C *c = (C *)PSPNativeGUGetMemory(4 * sizeof(C));
        const short cx = pairedOverlay ? 240 + x * 240 / 256 : bigX + x * bigW / 256;
        const short cy = pairedOverlay ? 46 + y * 180 / 192 : bigY + y * bigH / 192;
        u32 col = down ? 0xff00ffff : 0xffffffff;
        c[0] = {col, short(cx - 3), cy, 0};
        c[1] = {col, short(cx + 3), cy, 0};
        c[2] = {col, cx, short(cy - 3), 0};
        c[3] = {col, cx, short(cy + 3), 0};
        sceGuDisable(GU_TEXTURE_2D);
        sceGuDrawArray(GU_LINES, GU_COLOR_8888 | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 4, 0, c);
    }
    sceKernelDcacheWritebackAll();
#ifdef OPT_GE_ASYNC
    if (useAsync) {
        unsigned used = sceGuCheckList();
        if (used > asList2DHigh)
            asList2DHigh = used;
        GuFinishCounted();
#ifdef OPT_GE_ASYNC_VERIFY
        verifyUsed = used;
        verifyHash = AsyncResourceHash(used);
        verifyArmed = true;
#endif
        sceKernelWaitSema(flipLock, 1, nullptr);
        pend.valid = true;
        pend.target = geFinishSent;
        pend.offset = displayOffset;
        pend.queuedUs = sceKernelGetSystemTimeLow();
        memcpy(pend.text, PSPNativeOverlayText, sizeof(pend.text));
        pend.text[sizeof(pend.text) - 1] = 0;
        asAsync++;
        sceKernelSignalSema(flipLock, 1);
        sceKernelSetEventFlag(flipEvt, 1);
        convertUs = sceKernelGetSystemTimeLow() - t2;
        last2DUs = sceKernelGetSystemTimeLow() - t0;
        lastReadbackUs = 0;
#ifdef PSPOKE_FULLDEX
        static unsigned lastHM, hmCount, hmTotal, hmPeak;
        if (FullDex::hmSprites) {
            unsigned now = sceKernelGetSystemTimeLow();
            if (lastHM) {
                unsigned delta = now - lastHM;
                hmTotal += delta;
                ++hmCount;
                if (delta > hmPeak)
                    hmPeak = delta;
            }
            lastHM = now;
        } else if (lastHM) {
            if (hmCount)
                PSPNativeMemLog("[HM] frames=%u backdrop=%u avg_us=%u max_us=%u", hmCount, FullDex::hmHits,
                                hmTotal / hmCount, hmPeak);
            lastHM = hmCount = hmTotal = hmPeak = FullDex::hmHits = 0;
        }
        if (FullDex::gymBanner()) {
            leaderDraw += drawUs;
            leaderPresent += sceKernelGetSystemTimeLow() - leaderStart;
        }
#endif
        displayOffset ^= 0x88000;
        frames++;
        if (frames % 300 == 0)
            printf("[GU2D] frames=%u ge A=%u B=%u soft A=%u B=%u\n", frames, statGe[0], statGe[1],
                   statFallback[0], statFallback[1]);
        if (frames % 600 == 0)
            AsyncLogWindow();
        return 0;
    }
    if (asyncOn) {
        asSync++;
        if (frames % 600 == 599)
            AsyncLogWindow();
    }
#endif
    GuFinishCounted();
    GeSyncTimed(geSyncUs);
    if (PSPNativeOverlayText[0]) {
        if (!overlayInit) {
            pspDebugScreenInitEx((void *)0x44000000, PSP_DISPLAY_PIXEL_FORMAT_8888, 0);
            overlayInit = true;
        }
        pspDebugScreenSetOffset(displayOffset);
        pspDebugScreenSetXY(67 - (int)strlen(PSPNativeOverlayText), 33);
        pspDebugScreenSetTextColor(0xFF00FF00);
        pspDebugScreenSetBackColor(0xFF000000);
        pspDebugScreenPrintf("%s", PSPNativeOverlayText);
    }
    convertUs = sceKernelGetSystemTimeLow() - t2;
    last2DUs = sceKernelGetSystemTimeLow() - t0;
    lastReadbackUs = 0;
    if (waitForVblank)
        sceDisplayWaitVblankStart();
    sceDisplaySetFrameBuf((void *)((u8 *)sceGeEdramGetAddr() + displayOffset), 512,
                          PSP_DISPLAY_PIXEL_FORMAT_8888, PSP_DISPLAY_SETBUF_NEXTFRAME);
    displayOffset ^= 0x88000;
    frames++;
    if (frames % 300 == 0)
        printf("[GU2D] frames=%u ge A=%u B=%u soft A=%u B=%u\n", frames, statGe[0], statGe[1],
               statFallback[0], statFallback[1]);
    return 0;
}
extern "C" void PSPNativeRenderShutdown() {
#ifdef OPT_GE_ASYNC
    if (asyncOn) {
        if (openFrame)
            GuFinishCounted();
        sceGuSync(0, 0);
        AsyncSettle();
        if (openFrame) {
            PSPNativeG3TexturesComplete();
            openFrame = false;
        }
        flipQuit = 1;
        sceKernelSetEventFlag(flipEvt, 1);
        sceKernelWaitThreadEnd(flipThread, nullptr);
        sceKernelDeleteThread(flipThread);
        sceGuSetCallback(GU_CALLBACK_FINISH, nullptr);
        sceKernelDeleteEventFlag(flipEvt);
        sceKernelDeleteSema(flipLock);
        flipEvt = flipLock = flipThread = -1;
        asyncOn = false;
    }
#endif
    if (openFrame) {
        sceGuFinish();
        sceGuSync(0, 0);
        PSPNativeG3TexturesComplete();
        openFrame = false;
    }
    if (initialized) {
        sceGuSync(0, 0);
        PSPNativeG3Release();
        ReleaseAtlases();
        sceGuDisplay(GU_FALSE);
        sceGuTerm();
        initialized = false;
    }
}
extern "C" unsigned PSPNativeRenderTestPixel(unsigned e, unsigned x, unsigned y) {
    u32 c = __builtin_allegrex_wsbw(raw[e & 1][(y % 192) * 256 + (x % 256)]);
    return (c >> 8) | (c << 24);
}
extern "C" void PSPNativeRenderGetTimings(unsigned *r, unsigned *s) {
    if (r)
        *r = lastReadbackUs;
    if (s)
        *s = last2DUs;
}
extern "C" unsigned RenderStage(unsigned stage) {
    return stage == 0 ? bindUs : stage == 1 ? drawUs : convertUs;
}
extern "C" int PSPNativeRenderPresent() {
    return Present(true);
}
extern "C" int PSPNativeRenderPresentNoWait() {
    return Present(false);
}
