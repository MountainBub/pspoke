// SPDX-License-Identifier: GPL-3.0
// Platinum scene rules and crop coordinates adapted from guilhermeG23/pokemon-fulldex
// 6ced2c1, frontend/main.cpp (ptApp and gen4BattleInput) and frontend/platinum.h.
// Native overlay callbacks replace FuncWatch. Draw directly from the two GE
// textures, with a temporary sprite layer in EDRAM and no CPU readback.
#pragma once
#ifdef PSPOKE_SOULSILVER
#include "../shared/ss_scenes.h"
#endif
namespace FullDex {
enum Scene {
    Top,
    Field,
    Party,
    Pair,
    Bottom,
    YesNo,
    Ball,
    First,
    Commands,
    Moves,
    Arena,
    Starter,
    Registration,
    Launch,
    Bag,
    PC,
    Map,
    Phone
};
static Scene scene = Top;
// Show both engines before the first application, through the opening
// and title, including the attract loop after an idle title screen.
#ifdef PSPOKE_SOULSILVER
// SoulSilver controls both screens directly during its opening.
static bool bootPair = false;
#else
static bool bootPair = true;
#endif
extern "C" void FullDexBootPair(int active) {
    bootPair = active != 0;
}
// The League fight uses a frozen field, two portraits and live particles.
static int eliteState = -1;
static bool eliteSaved;
static unsigned eliteFrame;
extern "C" void FullDexEliteState(int state) {
    if (state <= 0 || state >= 14)
        eliteSaved = false;
    eliteFrame = frames;
    eliteState = state;
}
static bool eliteActive() {
    return eliteState >= 1 && eliteState < 14 && frames - eliteFrame < 3;
}
// Two 192px ribbons originally cover [-24,280). Moving each 24px
// leaves six pixels of overscan per side and a 32px overlap under VS.
extern "C" int FullDexEliteShift() {
    return SingleLayout() && displayMode != 2 ? 24 : 0;
}
static int gymState = -1;
static unsigned gymFrame;
static bool gymTransition() {
    return gymState >= 0 && frames - gymFrame < 180;
}
static bool gymBanner() {
    return gymTransition() && gymState >= 3 && gymState < 15;
}
static unsigned gymDim;
static bool reuseGymWorld;
static int barTop, barBottom;
// The GE owns this buffer exclusively. Keep it separate from the depth
// and engine B scratch areas, which the banner and field scaler share.
alignas(64) static u32 gymBackdrop[480 * 272];
static unsigned hmHits;
static unsigned backdropFrame = ~0u, backdropDim, backdropHits;
static unsigned poisonFrame;
static int poisonOffset;
extern "C" void FullDexPoisonOffset(int pixels) {
    poisonFrame = frames;
    poisonOffset = pixels;
}
static int poisonShift(int row) {
    if (poisonFrame != frames)
        return 0;
    return (row / 10 & 1) ? poisonOffset : -poisonOffset;
}
static const void *flashMask;
static constexpr unsigned fieldOverlay = 0x1b8000;
extern "C" void FullDexGymState(int state) {
    gymState = state;
    gymFrame = frames;
}
#ifdef PSPOKE_SOULSILVER
static unsigned stamp = ~0u;
#else
static unsigned stamp;
#endif
static unsigned levelFrame = ~0u;
static bool levelPanel() {
    return levelFrame == frames;
}
static int selection;
static int sliceHeight, sliceOffset;
// The message strip is not ready during setup. Hide only that strip;
// the arena must show the game's own brightness from its first frame.
static unsigned introStart = ~0u;
static bool pendingBattleMessage() {
    return scene == Arena && stamp == frames && introStart != ~0u && frames - introStart < 12;
}
static const void *hmSprites;
static const void *banner, *levelCard, *hud, *world, *sides, *arenaImage;
// Each 64-texel slot includes a guard texel on either side of the crop.
// Bilinear filtering can sample half a texel outside it at high resolutions.
constexpr int marginWidth = 42, marginGuard = 1, marginSlot = 64;
constexpr int marginSpan = marginWidth + 2 * marginGuard;
static_assert(marginSpan <= marginSlot);
constexpr int arenaStride = 384, arenaWidth = 256 + 2 * marginWidth;
constexpr int registrationStride = (arenaWidth + 1 + 15) & ~15;
constexpr int arenaLeft = (arenaStride - arenaWidth) / 2;
static_assert(arenaLeft >= marginGuard);
static bool starterActive() {
    return stamp == frames && scene == Starter;
}
static unsigned menuFrame = ~0u;
static bool battlePanel() {
    return stamp == frames &&
           (scene == Arena || scene == First || scene == Commands || (scene == Moves && selection >= 0));
}
static void show(Scene next, int cursor = 0) {
    // Battle bag/party tasks take priority over a parent still checking input.
    if (stamp == frames && scene == Registration)
        return;
    if (stamp == frames && scene == Bottom && next >= First)
        return;
    stamp = frames;
    scene = next;
    selection = cursor;
}
// Copy at VBlank so queued draws never reference memory owned by an overlay.
struct WindowRows {
    bool active;
    s16 left[192], right[192];
    void draw() const {
        // Only stencil is writable. Batch the runs in list-owned memory,
        // capped so even a wrapping window has bounded scratch overhead.
        struct Point {
            s16 x, y, z;
        };
        Point *points = nullptr;
        int count = 0;
        auto flush = [&]() {
            if (count)
                sceGuDrawArray(GU_SPRITES, GU_VERTEX_16BIT | GU_TRANSFORM_2D, count, 0, points);
            count = 0;
        };
        auto rect = [&](int x, int y, int right, int end) {
            if (x >= right)
                return;
            if (!count)
                points = (Point *)PSPNativeGUGetMemory(128 * sizeof(Point));
            points[count++] = {(s16)x, (s16)y, 0};
            points[count++] = {(s16)right, (s16)end, 0};
            if (count == 128)
                flush();
        };
        for (int y = 0; y < 192;) {
            int end = y + 1;
            while (end < 192 && left[end] == left[y] && right[end] == right[y])
                ++end;
            int l = left[y] & 255, r = right[y] == 256 ? 256 : right[y] & 255;
            if (l > r) {
                rect(l, y, 256, end);
                rect(0, y, r, end);
            } else if (l < r)
                rect(l, y, r, end);
            y = end;
        }
        flush();
    }
};
static WindowRows windows[2][2];
struct Canvas {
    const void *top, *bottom;
    int filter;
    bool dsWide = false;
    unsigned masterBrightness = 0;
    bool whiteTransition() const {
        // While the map is unloaded the field callback stops. A saturated
        // white screen has no panel artwork to preserve at 4:3.
        return (masterBrightness >> 14) == 1 && (masterBrightness & 31) >= 16;
    }
    // Map shared edges once so adjoining panels meet exactly. The arena
    // assembly pass uses unmodified texture coordinates in its own target.
    int px(int x) const {
        return dsWide ? 70 + (x * arenaWidth + 240) / 480 : x;
    }
    int py(int y) const {
        return dsWide ? 40 + (y * 192 + 136) / 272 : y;
    }
    void crop(const void *texture, int u, int v, int w, int h, int x, int y, int dx, int dy) const {
        int stride = texture == world && world                                              ? sceneStride
                     : texture == sides                                                     ? 128
                     : (texture == arenaImage || texture == banner || texture == hmSprites) ? arenaStride
                                                                                            : 256;
        if (texture == arenaImage && arenaImage && scene == Registration)
            stride = registrationStride;
        sceGuTexImage(0, stride > 256 ? 512 : stride, 256, stride, texture);
        // G3X shifts only the world every ten DS lines during poison.
        if (world && texture == world && poisonShift(0) && h == 192 && dy == 272) {
            V *bands = (V *)PSPNativeGUGetMemory(40 * sizeof(V));
            int n = 0;
            for (int row = 0; row < 192; row += 10) {
                int end = row + 10 > 192 ? 192 : row + 10;
                int left = x + poisonShift(row) * dx / w;
                bands[n++] = {(s16)u, (s16)row, (s16)px(left), (s16)py(y + (row * dy + 96) / 192), 0};
                bands[n++] = {(s16)(u + w), (s16)end, (s16)px(left + dx), (s16)py(y + (end * dy + 96) / 192),
                              0};
            }
            sceGuDrawArray(GU_SPRITES, GU_TEXTURE_16BIT | GU_VERTEX_16BIT | GU_TRANSFORM_2D, n, 0, bands);
            return;
        }
        V *p = (V *)PSPNativeGUGetMemory(2 * sizeof(V));
        p[0] = {(s16)u, (s16)v, (s16)px(x), (s16)py(y), 0};
        p[1] = {(s16)(u + w), (s16)(v + h), (s16)px(x + dx), (s16)py(y + dy), 0};
        sceGuDrawArray(GU_SPRITES, GU_TEXTURE_16BIT | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 2, 0, p);
    }
    void panel(const void *image, bool flat = false) const {
        // Fixed 4:3 art stays centred. Never extend a column of UI pixels
        // into the margins (health bars, labels and frames can touch an edge).
        if (flat)
            crop(image, 1, 140, 1, 1, 0, 0, 480, 272);
        sceGuTexFilter(filter, filter);
        crop(image, 0, 0, 256, 192, 59, 0, 362, 272);
    }
    void joinRegistration() const {
        // The registration NSCR has a two-row title, fourteen rows of
        // artwork and eight rows of description. Keep the entire middle
        // contiguous: the caught sprite travels from x=48 to x=128.
        constexpr int margin = (arenaWidth - 256) / 2;
        constexpr int columns = (margin + 7) / 8;
        // One extra row and column keep linear filtering inside the page.
        constexpr int pairs = 2 * columns * 14 + 2 * columns + 2 * ((margin + 1) / 2) + 7;
        constexpr int guards = 14 + 2 + 2 * ((margin + 1) / 2) + 3 + 1;
        V *verts = (V *)PSPNativeGUGetMemory(2 * (pairs + guards) * sizeof(V));
        int n = 0;
        auto rect = [&](int u, int v, int w, int h, int x, int y) {
            verts[n++] = {(s16)u, (s16)v, (s16)x, (s16)y, 0};
            verts[n++] = {(s16)(u + w), (s16)(v + h), (s16)(x + w), (s16)(y + h), 0};
        };
        sceGuTexImage(0, 256, 256, 256, top);
        // Copy blank parts of the title and paper at the original density.
        for (int i = 0; i < margin; i += 8) {
            const int w = margin - i < 8 ? margin - i : 8;
            rect(216, 0, w, 16, 24 + i, 0);
            rect(216, 0, w, 16, margin + 232 + i, 0);
        }
        for (int i = 0; i < margin; i += 2) {
            const int w = margin - i < 2 ? margin - i : 2;
            rect(29, 128, w, 64, 30 + i, 128);
            rect(225, 128, w, 64, margin + 226 + i, 128);
        }
        // Avoid the yellow nameplate on row 2 and the footprint on rows 11-14.
        for (int row = 2; row < 16; row++) {
            const int y = row * 8;
            const int v = row == 2 || row == 10 || row == 15 ? y : row < 10 ? 64 : 112;
            const int u = row == 2 ? 0 : row >= 11 && row < 15 ? 144 : 248;
            for (int i = 0; i < margin; i += 8) {
                const int w = margin - i < 8 ? margin - i : 8;
                rect(u + 8 - w, v, w, 8, margin - i - w, y);
                rect(u, v, w, 8, margin + 256 + i, y);
            }
        }
        rect(0, 0, 24, 16, 0, 0);
        rect(24, 0, 208, 16, margin + 24, 0);
        rect(232, 0, 24, 16, arenaWidth - 24, 0);
        rect(0, 16, 256, 112, margin, 16);
        rect(0, 128, 30, 64, 0, 128);
        rect(30, 128, 196, 64, margin + 30, 128);
        rect(226, 128, 30, 64, arenaWidth - 30, 128);
        // Duplicate the last texels into the filter guard, including the corner.
        const int end = n;
        for (int i = 0; i < end; i += 2) {
            const V a = verts[i], b = verts[i + 1];
            if (b.x == arenaWidth)
                rect(b.u - 1, a.v, 1, b.y - a.y, b.x, a.y);
            if (b.y == 192)
                rect(a.u, b.v - 1, b.x - a.x, 1, a.x, b.y);
            if (b.x == arenaWidth && b.y == 192)
                rect(b.u - 1, b.v - 1, 1, 1, b.x, b.y);
        }
        sceGuTexFilter(GU_NEAREST, GU_NEAREST);
        sceGuDrawArray(GU_SPRITES, GU_TEXTURE_16BIT | GU_VERTEX_16BIT | GU_TRANSFORM_2D, n, 0, verts);
    }
    void joinArena() const {
        // Copy at 1:1 before filtering. Include the outer guards, but keep
        // the original DS pixels at both inner edges of the arena.
        sceGuTexFilter(GU_NEAREST, GU_NEAREST);
        constexpr int span = marginWidth + marginGuard;
        crop(sides, 0, 0, span, 144, arenaLeft - marginGuard, 0, span, 144);
        crop(top, 0, 0, 256, 144, arenaLeft + marginWidth, 0, 256, 144);
        crop(sides, marginSlot + marginGuard, 0, span, 144, arenaLeft + marginWidth + 256, 0, span, 144);
    }
    void arena() const {
        if (!hud) {
            crop(top, 0, 0, 256, 192, 0, 0, 480, 272);
            return;
        }
        // A single sampling grid crosses both joins. Health boxes retain
        // their independent anchors and original proportions.
        sceGuTexFilter(filter, filter);
        if (arenaImage)
            crop(arenaImage, arenaLeft, 0, arenaWidth, 144, 0, 0, 480, 204);
        else
            crop(top, 0, 0, 256, 144, 0, 0, 480, 204);
        sceGuEnable(GU_ALPHA_TEST);
        sceGuAlphaFunc(GU_GREATER, 127, 255);
        crop(hud, 0, 0, 256, 72, 0, 0, 362, 102);
        crop(hud, 0, 72, 256, 72, 118, 102, 362, 102);
        if (levelCard) {
            // Keep the stat frame above the normal player gauge. The optional
            // party header fits alongside it with its original sprite offsets.
            crop(levelCard, 128, 48, 128, 112, 352, 8, 128, 112);
            crop(levelCard, 128, 0, 128, 48, 224, 8, 128, 48);
        }
        sceGuDisable(GU_ALPHA_TEST);
    }
    // An enlarged destination pixel overlaps at most two source texels per
    // axis. Position a linear sample so its weights equal those overlaps.
    static float sampleCenter(int i, int src, int dst) {
        int base = i * src / dst;
        int spill = (i + 1) * src - (base + 1) * dst;
        return base + 0.5f + (spill > 0 ? float(spill) / src : 0.0f);
    }
    // Keep the VS strip live until composition. During the short reveal
    // sample the field directly, leaving the entire scaling scratch area idle.
    static bool useAreaField(int mode, int width) {
        return mode == 4 && width == arenaWidth && !banner && !hmSprites;
    }
    static int fieldScaleFormat() {
        return flashMask ? GU_PSM_5650 : GU_PSM_8888;
    }
    void areaField() const {
        struct Vertex {
            float u, v, x, y, z;
        };
        static Vertex cols[960] __attribute__((aligned(64)));
        static Vertex rows[544] __attribute__((aligned(64)));
        static bool ready = false;
        if (!ready) {
            for (int x = 0; x < 480; x++) {
                float u = sampleCenter(x, arenaWidth, 480);
                cols[2 * x] = {u, 0, float(x), 0, 0};
                cols[2 * x + 1] = {u, 192, float(x + 1), 192, 0};
            }
            for (int y = 0; y < 272; y++) {
                float v = sampleCenter(y, 192, 272);
                rows[2 * y] = {0, v, 0, float(y), 0};
                rows[2 * y + 1] = {480, v, 480, float(y + 1), 0};
            }
            sceKernelDcacheWritebackRange(cols, sizeof cols);
            sceKernelDcacheWritebackRange(rows, sizeof rows);
            ready = true;
        }
        // The single-screen field consumes only engine A. Reuse engine B
        // and the completed depth buffer for the horizontal pass.
        constexpr unsigned tmp = VRAM_ENGINE[1];
        static_assert(tmp + 512 * 192 * 4 <= 0x200000);
        // The Flash mask is live until the final composite.
        // Keep the RGB intermediate inside engine B on those frames.
        static_assert(tmp + 512 * 192 * 2 <= fieldOverlay);
        const int format = fieldScaleFormat();
        constexpr int flags = GU_TEXTURE_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_2D;
        sceGuDrawBufferList(format, (void *)tmp, 512);
        // Resolve mesh cracks before the second pass. The PSP stores
        // stencil in destination alpha, so only carry RGB between passes.
        sceGuScissor(0, 0, 480, 192);
        // The shifted crack fill leaves two columns of reused VRAM
        // untouched. Transparent world pixels would expose old RGB there.
        constexpr int shift = 2;
        sceGuDisable(GU_TEXTURE_2D);
        FillRect(0, 0, shift, 192);
        sceGuEnable(GU_TEXTURE_2D);
        crop(world, 0, 0, sceneWidth, 192, shift, 0, 480, 192);
        sceGuEnable(GU_BLEND);
        sceGuBlendFunc(GU_ADD, GU_FIX, GU_ONE_MINUS_SRC_ALPHA, 0xffffff, 0);
        sceGuDrawArray(GU_SPRITES, flags, 960, 0, cols);
        sceGuDisable(GU_BLEND);
        sceGuTexFlush();
        sceGuDrawBufferList(GU_PSM_8888, (void *)(uintptr_t)displayOffset, 512);
        sceGuScissor(0, 0, 480, 272);
        sceGuTexMode(format, 0, 0, 0);
        sceGuTexImage(0, 512, 256, 512, (u8 *)sceGeEdramGetAddr() + tmp);
        sceGuDrawArray(GU_SPRITES, flags, 544, 0, rows);
        sceGuTexMode(GU_PSM_8888, 0, 0, 0);
    }
    void fieldBackground() const {
        if (!world) {
            crop(top, 0, 0, 256, 192, 0, 0, 480, 272);
            return;
        }
        // Tiny cracks between adjoining field meshes expose the transparent
        // clear colour. Supply a neighbouring sample behind uncovered pixels.
        if (useAreaField(displayMode, sceneWidth) && !poisonShift(0)) {
            areaField();
        } else {
            crop(world, 0, 0, sceneWidth, 192, 2, 0, 480, 272);
            sceGuEnable(GU_BLEND);
            sceGuBlendFunc(GU_ADD, GU_FIX, GU_ONE_MINUS_SRC_ALPHA, 0xffffff, 0);
            crop(world, 0, 0, sceneWidth, 192, 0, 0, 480, 272);
            // Reinforce edges on the same pixel grid. Skip transparent seams
            // so the neighbouring fill survives, then restore filtering for UI.
            if (filter == GU_LINEAR && fieldSharpness) {
                unsigned weight = (fieldSharpness * 255 + 50) / 100;
                sceGuEnable(GU_ALPHA_TEST);
                sceGuAlphaFunc(GU_EQUAL, 255, 255);
                sceGuTexFilter(GU_NEAREST, GU_NEAREST);
                sceGuBlendFunc(GU_ADD, GU_FIX, GU_FIX, weight * 0x010101, (255 - weight) * 0x010101);
                crop(world, 0, 0, sceneWidth, 192, 0, 0, 480, 272);
                sceGuTexFilter(filter, filter);
                sceGuDisable(GU_ALPHA_TEST);
            }
        }
        sceGuDisable(GU_BLEND);
        if (flashMask) {
            sceGuEnable(GU_ALPHA_TEST);
            sceGuAlphaFunc(GU_GREATER, 127, 255);
            // Extend only the outside columns of the Flash mask.
            crop(flashMask, 0, 0, 1, 192, 0, 0, 59, 272);
            crop(flashMask, 0, 0, 256, 192, 59, 0, 362, 272);
            crop(flashMask, 255, 0, 1, 192, 421, 0, 59, 272);
            sceGuDisable(GU_ALPHA_TEST);
        }
        // Only BG0 and the backdrop darken when the leader is revealed.
        if (gymDim)
            DrawBrightness(2, gymDim, 480, 272);
    }
    void field() const {
        static bool savedHM;
        const bool cache =
            world && (hmSprites || (banner && gymBanner())) && !dsWide && !flashMask && !poisonShift(0);
        auto *screen = (u8 *)sceGeEdramGetAddr() + displayOffset;
        if (cache && (hmSprites ? savedHM : (!savedHM && reuseGymWorld)) && backdropFrame + 1 == frames &&
            backdropDim == gymDim) {
            sceGuCopyImage(GU_PSM_8888, 0, 0, 480, 272, 480, gymBackdrop, 0, 0, 512, screen);
            sceGuTexSync();
            if (hmSprites)
                ++hmHits;
            else
                ++backdropHits;
        } else {
            fieldBackground();
            if (!world)
                return;
            if (cache) {
                sceGuCopyImage(GU_PSM_8888, 0, 0, 480, 272, 512, screen, 0, 0, 480, gymBackdrop);
                sceGuTexSync();
            }
        }
        if (cache) {
            savedHM = hmSprites != nullptr;
            backdropFrame = frames;
            backdropDim = gymDim;
        }
        // Keep text and sprites at their original aspect ratio. FullDex
        // aligns the X menu to the right edge and centres other overlays.
        sceGuEnable(GU_ALPHA_TEST);
        sceGuAlphaFunc(GU_GREATER, 127, 255);
        if (gymBanner() && banner) {
            sceGuTexFlush(); // BG3 was a render target earlier in this list.
            // Keep the full scaling grid but skip transparent rows.
            if (!dsWide && barBottom > barTop)
                sceGuScissor(0, barTop, 480, barBottom);
            crop(banner, 0, 0, arenaWidth, 192, 0, 0, 480, 272);
            if (!dsWide)
                sceGuScissor(0, 0, 480, 272);
            // Only transparent foreground remains between the two anchors.
            const int cut = gymState < 6 ? 152 : 104;
            const int left = (cut * 362 + 128) / 256;
            crop(top, 0, 0, cut, 192, 0, 0, left, 272);
            crop(top, cut, 0, 256 - cut, 192, left + 118, 0, 362 - left, 272);
        } else
            crop(top, 0, 0, 256, 192, menuFrame == frames ? 118 : 59, 0, 362, 272);
        sceGuDisable(GU_ALPHA_TEST);
    }
    void button(int id, int u, int v, int w, int h, int x, int y, int dx, int dy) const {
        if (selection == id) {
            struct Point {
                u32 color;
                s16 x, y, z;
            };
            auto p = (Point *)PSPNativeGUGetMemory(2 * sizeof(Point));
            p[0] = {0xffffffff, (s16)px(x - 2), (s16)py(y - 2), 0};
            p[1] = {0xffffffff, (s16)px(x + dx + 2), (s16)py(y + dy + 2), 0};
            sceGuDisable(GU_TEXTURE_2D);
            sceGuDrawArray(GU_SPRITES, GU_COLOR_8888 | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 2, 0, p);
            sceGuEnable(GU_TEXTURE_2D);
        }
        // Scale the artwork uniformly. Only repeat the plain inner
        // columns on either side, as in FullDex's gen4BattleInput.
        int tile = u + 3;
        if (v == 154 && u == 188)
            tile = u; // clear margin before the Pokémon label
        int width = (w * dy + h / 2) / h;
        if (width > dx)
            width = dx;
        int left = (dx - width) / 2, right = dx - width - left;
        if (left)
            crop(bottom, tile, v, 2, h, x, y, left, dy);
        crop(bottom, u, v, w, h, x + left, y, width, dy);
        // On the Pokémon button the left edge of the source touches
        // the dark border. Keep the bilinear footprint inside the green
        // margin when repeating it beside the final letter.
        if (right && v == 154 && u == 188)
            crop(bottom, u + 1, v, 1, h, x + left + width, y, right, dy);
        else if (right)
            crop(bottom, tile, v, 2, h, x + left + width, y, right, dy);
    }
    void battle(Scene s) const {
        arena();
        // Message box on the left, closed with its right border.
        crop(top, 0, 144, 159, 48, 0, 204, 225, 68);
        crop(top, 246, 144, 10, 48, 225, 204, 15, 68);
        sceGuDisable(GU_TEXTURE_2D);
        FillRect(px(240), py(204), px(480), py(272));
        sceGuEnable(GU_TEXTURE_2D);
        sceGuTexFilter(GU_LINEAR, GU_LINEAR);
        if (s == Moves) {
            for (int i = 0; i < 4; i++)
                button(i, 3 + 128 * (i % 2), 35 + 64 * (i / 2), 122, 40, 244 + 118 * (i % 2),
                       208 + 32 * (i / 2), 114, 28);
        } else {
            button(0, 39, 64, 178, 34, 244, s == First ? 224 : 208, s == First ? 232 : 152, 28);
            if (s == Commands) {
                sceGuTexFilter(GU_NEAREST, GU_NEAREST);
                sceGuEnable(GU_COLOR_TEST);
                sceGuColorFunc(GU_NOTEQUAL, 0xc6c6c6, 0xffffff);
                for (int i = 0; i < 6; i++)
                    crop(bottom, 4 + 19 * i, 5, 17, 17, 415 + 16 * (i % 3), 208 + 15 * (i / 3), 12, 12);
                sceGuDisable(GU_COLOR_TEST);
                sceGuTexFilter(GU_LINEAR, GU_LINEAR);
                button(1, 12, 154, 56, 33, 244, 240, 74, 28);
                button(3, 100, 162, 56, 30, 322, 240, 76, 28);
                button(2, 188, 154, 56, 33, 402, 240, 74, 28);
            }
        }
    }
    // Use the same scene expiry rule as draw(). Never reuse a hidden
    // engine's previous image when switching to a touch-screen layout.
    static Scene currentScene() {
#ifdef PSPOKE_SOULSILVER
        if (soulSilverWide && stamp != frames)
            return Pair;
#endif
        return stamp == frames ? scene : Top;
    }
    static bool topOnly() {
#ifdef PSPOKE_SOULSILVER
        if (soulSilverWide && menuFrame == frames)
            return false;
#endif
        if (sliceHeight > 0)
            return true;
        switch (currentScene()) {
        case Registration:
        case Top:
        case Field:
        case Starter:
        case Arena:
        case Party:
            return true;
        default:
            return false;
        }
    }
    void drawPair() const {
        sceGuTexFilter(GU_LINEAR, GU_LINEAR);
        crop(top, 0, 0, 256, 192, 0, 46, 240, 180);
        crop(bottom, 0, 0, 256, 192, 240, 46, 240, 180);
    }
    void draw() const {
        Scene s = levelCard ? Arena : currentScene();
#if !defined(PSPOKE_FULLDEX) || defined(PSP_NATIVE_DEV)
        static Scene last = Top;
        if (last != s) {
            PSPNativeMemLog("[FullDex] frame=%u scene=%d", frames, (int)s);
            last = s;
        }
#endif
        sceGuTexFilter(filter, filter);
        if (sliceHeight > 0) {
            // Alternate the source scroll direction, leaving the cleared
            // framebuffer visible beyond the edge of each strip.
            const int shift = sliceOffset < 0 ? -sliceOffset : sliceOffset;
            if (shift >= 256)
                return;
            const int pixels = (shift * 480 + 128) / 256;
            if (sliceHeight == 96 && world) {
                // The camera already renders a wide image. Slide it at
                // full width, keeping the ball on the square-pixel grid.
                for (int half = 0; half < 2; half++) {
                    bool left = (sliceOffset > 0) != (half != 0);
                    int cut = (shift * sceneWidth + 128) / 256;
                    crop(world, left ? cut : 0, half * 96, sceneWidth - cut, 96, left ? 0 : pixels,
                         half * 136, 480 - pixels, 136);
                }
                sceGuEnable(GU_ALPHA_TEST);
                sceGuAlphaFunc(GU_GREATER, 127, 255);
                for (int half = 0; half < 2; half++) {
                    bool left = (sliceOffset > 0) != (half != 0);
                    int clipped = pixels > 59 ? pixels - 59 : 0;
                    if (clipped >= 362)
                        continue;
                    int cut = (clipped * 256 + 181) / 362;
                    crop(top, left ? cut : 0, half * 96, 256 - cut, 96,
                         left ? (pixels < 59 ? 59 - pixels : 0) : 59 + pixels, half * 136, 362 - clipped,
                         136);
                }
                sceGuDisable(GU_ALPHA_TEST);
                return;
            }
            const int height = shift ? sliceHeight : 192;
            const int strips = (191 / height) + 1;
            auto *p = (V *)PSPNativeGUGetMemory(2 * strips * sizeof(V));
            int y = 0, screenY = 0;
            bool left = sliceOffset > 0;
            for (int n = 0; n < strips; ++n, left = !left) {
                int end = y + height < 192 ? y + height : 192;
                int screenEnd = end * 272 / 192;
                p[2 * n] = {(s16)(left ? shift : 0), (s16)y, (s16)px(left ? 0 : pixels), (s16)py(screenY), 0};
                p[2 * n + 1] = {(s16)(left ? 256 : 256 - shift), (s16)end, (s16)px(left ? 480 - pixels : 480),
                                (s16)py(screenEnd), 0};
                y = end;
                screenY = screenEnd;
            }
            sceGuTexImage(0, 256, 256, 256, top);
            sceGuDrawArray(GU_SPRITES, GU_TEXTURE_16BIT | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 2 * strips, 0,
                           p);
            return;
        }
        switch (s) {
#ifdef PSPOKE_SOULSILVER
        // FullDex 6ced2c1 frontend/main.cpp, SoulSilver appActive crops.
        case Launch:
            crop(bottom, 2, 96, 1, 1, 0, 0, 480, 272);
            panel(bottom);
            break;
        case Bag:
        case Phone: {
            const bool bag = s == Bag;
            const int width = bag ? 288 : 278, left = (480 - width) / 2, split = bag ? 56 : 63;
            crop(top, 0, bag ? 142 : 16, 256, bag ? 50 : 58, left, 0, width, split);
            crop(bottom, 0, 0, 256, 192, left, split, width, 272 - split);
            break;
        }
        case PC:
            crop(top, 236, 100, 1, 1, 0, 0, 480, 272);
            crop(top, 0, 34, 216, 156, 0, 57, 220, 158);
            crop(bottom, 0, 0, 256, 192, 220, 38, 260, 195);
            break;
        case Map:
            crop(top, 0, 64, 256, 128, 0, 76, 240, 120);
            crop(bottom, 0, 0, 256, 192, 240, 46, 240, 180);
            break;
#endif
        case Registration:
            if (arenaImage)
                crop(arenaImage, 0, 0, arenaWidth, 192, 0, 0, 480, 272);
            else
                panel(top);
            break;
        case Field:
            field();
#ifdef PSPOKE_SOULSILVER
            if (soulSilverWide && menuFrame == frames) {
                sceGuTexFilter(filter, filter);
                crop(bottom, 4, 0, 161, 192, 295, 27, 182, 218);
            }
#endif
            if (hmSprites) {
                sceGuEnable(GU_ALPHA_TEST);
                sceGuAlphaFunc(GU_GREATER, 127, 255);
                crop(hmSprites, 0, 0, arenaWidth, 192, 0, 0, 480, 272);
                sceGuDisable(GU_ALPHA_TEST);
            }
            break;
        case Starter:
            if (!hud) {
                panel(top);
                break;
            }
            crop(top, 0, 0, 256, 192, 0, 0, 480, 272);
            if (world) {
                // Premultiplied 3D case and preview over BG2, below the cursor.
                sceGuEnable(GU_BLEND);
                sceGuBlendFunc(GU_ADD, GU_FIX, GU_ONE_MINUS_SRC_ALPHA, 0xffffff, 0);
                crop(world, 0, 0, sceneWidth, 192, 0, 0, 480, 272);
                sceGuDisable(GU_BLEND);
            }
            sceGuEnable(GU_ALPHA_TEST);
            sceGuAlphaFunc(GU_GREATER, 127, 255);
            crop(hud, 0, 0, 256, 192, 59, 0, 362, 272);
            sceGuDisable(GU_ALPHA_TEST);
            break;
        case Arena:
            arena();
            if (hud && !pendingBattleMessage())
                crop(top, 0, 144, 256, 48, 59, 204, 362, 68);
            break;
        case Pair:
            drawPair();
            break;
        case Party:
            panel(top, true);
            break;
        case Bottom:
            panel(bottom);
            break;
        case YesNo:
            panel(top);
            crop(bottom, 94, 64, 54, 74, 398, 49, 76, 105);
            break;
        case Ball:
            panel(top);
            crop(bottom, 56, 24, 146, 148, 350, 39, 124, 126);
            break;
        case Moves:
            // The original cursor can also navigate onto CANCEL.
            if (selection < 0) {
                panel(bottom);
                break;
            }
            [[fallthrough]];
        case First:
        case Commands:
            battle(s);
            break;
        default:
            if (gymTransition() || whiteTransition())
                crop(top, 0, 0, 256, 192, 0, 0, 480, 272);
            else
                panel(top);
            break;
        }
    }
};
} // namespace FullDex
extern "C" void FullDexStartMenu() {
    FullDex::menuFrame = frames;
}
static int FullDexBattleMargin() {
    return SingleLayout() && displayMode != 2 ? FullDex::marginWidth : 0;
}
extern "C" int FullDexTrainerExitDistance() {
    // The final throwing pose reaches beyond the original 40-pixel cutoff.
    return FullDexBattleMargin() ? FullDex::marginWidth + 64 : 40;
}
static bool hmRendering;
extern "C" void FullDexHMRendering(int active) {
    hmRendering = active != 0;
}
extern "C" int FullDexVisibleMargin() {
    if (hmRendering && SingleLayout() && displayMode != 2)
        return FullDex::marginWidth;
    return FullDex::battlePanel() ? FullDexBattleMargin() : 0;
}
extern "C" void FullDexLevelPanel() {
    FullDex::levelFrame = frames;
}
extern "C" void FullDexRegistration() {
    FullDex::show(FullDex::Registration);
}
extern "C" void FullDexArena() {
    // Battle_Main and the menu tasks can run in either order.
    if (FullDex::stamp != frames)
        FullDex::show(FullDex::Arena);
}
extern "C" void FullDexBattleIntro() {
    FullDex::FullDexEliteState(-1);
    FullDex::gymState = -1;
    FullDexArena();
    FullDex::introStart = frames;
}
extern "C" bool FullDexFieldActive() {
    return FullDex::stamp == frames && FullDex::scene == FullDex::Field;
}
extern "C" int FullDexStarter() {
    if (!SingleLayout() || displayMode == 2)
        return 0;
    FullDex::show(FullDex::Starter);
    return 1;
}
#ifdef PSPOKE_SOULSILVER
extern "C" void SSLayout(int app, int cursor) {
    using namespace FullDex;
    if (!soulSilverWide || !SingleLayout() || displayMode == 2)
        return;
    static const Scene scenes[] = {Launch, Bag, PC, Map, Phone, Pair, Bottom, Arena, First, Commands, Moves};
    static_assert(sizeof(scenes) / sizeof(*scenes) == SSMoves + 1);
    if ((unsigned)app <= SSMoves)
        show(scenes[app], cursor);
}
#endif
extern "C" int FullDexField() {
#ifdef PSPOKE_SOULSILVER
    if (!soulSilverWide || (FullDex::stamp == frames && FullDex::scene != FullDex::Field))
        return 0;
#endif
    if (!SingleLayout() || displayMode == 2)
        return 0;
    FullDex::show(FullDex::Field);
    return 1;
}
extern "C" void FullDexPair() {
    FullDex::show(FullDex::Pair);
}
// A Pair alone can also be the Pokedex or a trade. Expire this hint every frame.
static unsigned spearPillarFrame = ~0u;
extern "C" void FullDexSpearPillar() {
    spearPillarFrame = frames;
    FullDexPair();
}
// The overlay displays the old VRAM C image while capturing the next one.
// Only the composed A+B pass is opaque. Raw 3D, initial seeds and other
// coefficients need the per-pixel alpha rules of the scanline compositor.
static bool SpearBlurSupported(u32 display, u32 capture, unsigned banks) {
    constexpr u32 blend = (1u << 31) | (2u << 29) | (3u << 20) | (2u << 16) | (12u << 8) | 4u;
    return spearPillarFrame == frames && (banks & 4) && capture == blend &&
           (display & 0xf008fu) == 0xa0008u;
}

// Two RGB5551 frames fit in the field overlay space while the 3D pass
// uses normal (256-wide) depth. Only the completed previous frame is read.
struct SpearHistory {
    static constexpr unsigned bytes = 256 * 192 * 2;
    static constexpr unsigned base = FullDex::fieldOverlay;
    static_assert(base + 2 * bytes <= 0x200000);
    unsigned index = 0;
    bool valid = false;
    unsigned pages[bytes / 4096] = {};

    unsigned previous() const { return base + index * bytes; }
    unsigned next() const { return base + (index ^ 1u) * bytes; }
    void advance() { index ^= 1u; }
    // A new capture seed or a clear by overlay100 supersedes the old image.
    void observe(const unsigned *bank) {
        for (unsigned i = 0; i < bytes / 4096; ++i) {
            if (pages[i] != bank[i])
                valid = false;
            pages[i] = bank[i];
        }
    }
};

extern "C" void FullDexParty() {
    FullDex::show(FullDex::Party);
}
extern "C" void FullDexBottom() {
    FullDex::show(FullDex::Bottom);
}
extern "C" void FullDexYesNo() {
    FullDex::show(FullDex::YesNo);
}
extern "C" void FullDexBall() {
    FullDex::show(FullDex::Ball);
}
extern "C" void FullDexBattle(int kind, int cursor) {
    using namespace FullDex;
    show(kind == 1 ? First : kind == 2 ? Commands : kind == 3 ? Moves : Bottom, cursor);
}

extern "C" void FullDexSlice(int height, int offset) {
    FullDex::sliceHeight = height;
    FullDex::sliceOffset = offset;
}

extern "C" void FullDexWindowRows(int engine, int window, const short *left, const short *right) {
    if ((unsigned)engine > 1 || (unsigned)window > 1)
        return;
    auto &rows = FullDex::windows[engine][window];
    rows.active = left && right;
    if (rows.active)
        for (int y = 0; y < 192; ++y) {
            rows.left[y] = left[y];
            rows.right[y] = right[y];
        }
}

extern "C" void FullDexBands(int engine, const unsigned char *mask, int inside) {
    auto &rows = FullDex::windows[engine][0];
    rows.active = mask != nullptr;
    if (mask)
        for (int y = 0; y < 192; ++y) {
            rows.left[y] = 0;
            rows.right[y] = mask[y] == inside ? 256 : 0;
        }
}
