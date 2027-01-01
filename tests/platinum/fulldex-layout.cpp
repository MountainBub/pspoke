// Host-side checks for the PSP draw list. Run from the project root with
// g++ -std=c++17 tests/platinum/fulldex-layout.cpp -o /tmp/fd-test && /tmp/fd-test
#include <cassert>
#include <initializer_list>
#include <cstdint>
#include <cstdlib>
using u32 = uint32_t;
using s16 = int16_t;
struct V {
    s16 u, v, x, y, z;
};
enum {
    GU_NOTEQUAL,
    GU_COLOR_TEST,
    GU_NEAREST,
    GU_ALPHA_TEST,
    GU_GREATER,
    GU_LINEAR,
    GU_SPRITES,
    GU_TEXTURE_2D,
    GU_COLOR_8888 = 64,
    GU_PSM_8888,
    GU_BLEND,
    GU_ADD,
    GU_FIX,
    GU_ONE_MINUS_SRC_ALPHA,
    GU_VERTEX_16BIT = 8,
    GU_TRANSFORM_2D = 16,
    GU_PSM_5650 = 66,
    GU_TEXTURE_16BIT = 32
};
static unsigned frames;
static bool single = true;
static int displayMode, top, bottom, topDraws, bottomDraws, borders;
static const void *source;
static V endPoint;
static int hud, world, hpBoxes, sides, arenaImage, arenaDraws, starterDraws;
static bool joining;
static int nextX, bannerEdge = -1, streaks, streakDraws;
bool SingleLayout() {
    return single;
}
void PSPNativeMemLog(const char *, ...) {}
void sceGuColorFunc(int, int, int) {}
void sceGuAlphaFunc(int, int, int) {}
static int activeFilter, requestedFilter = GU_LINEAR;
void sceGuTexFilter(int minFilter, int magFilter) {
    assert(minFilter == magFilter);
    activeFilter = magFilter;
}
static bool blending;
static int sceneStride = 256, sceneWidth = 256, previewDraws;
static int darkness, weatherEdge, greenPadding;
void sceGuBlendFunc(int op, int src, int dst, int col, int) {
    assert(op == GU_ADD && src == GU_FIX && dst == GU_ONE_MINUS_SRC_ALPHA && col == 0xffffff);
}
void sceGuDisable(int state) {
    if (state == GU_BLEND)
        blending = false;
}
void sceGuEnable(int state) {
    if (state == GU_BLEND)
        blending = true;
}
static int rowRuns, batches, binds, stripOffset, stripHeight;
static bool trainerSplit;
static bool checkingRegistration;
static unsigned page[193][341];
static int areaStep;
void FillRect(int x, int y, int right, int end) {
    assert(x >= 0 && x < right && right <= 480 && y >= 0 && y < end && end <= 272);
    if (areaStep) {
        assert(areaStep == 1 && !blending && x == 0 && y == 0 && right == 2 && end == 192);
        ++areaStep;
        return;
    }
    ++rowRuns;
}
void sceGuTexImage(int, int width, int, int stride, const void *src) {
    if (areaStep && width == 512) {
        assert(stride == 512);
        source = src;
        return;
    }
    if (checkingRegistration && src == &arenaImage)
        assert(width == 512 && stride == 352);
    else if (src == &arenaImage || src == &streaks || (src == &world && sceneStride == 384))
        assert(width == 512 && stride == 384);
    else
        assert(width == stride && stride == (src == &sides ? 128 : 256));
    ++binds;
    source = src;
}
void *PSPNativeGUGetMemory(unsigned size) {
    alignas(16) static unsigned char buf[8192];
    assert(size <= sizeof(buf));
    return buf;
}
void sceGuDrawArray(int, int flags, int count, void *, const void *vertices) {
    if (areaStep) {
        if (areaStep == 2) {
            auto p = static_cast<const V *>(vertices);
            assert(count == 2 && !blending && p[0].x == 2 && p[1].x >= 480);
        } else if (areaStep == 3)
            assert(blending && count == 960);
        else
            assert(areaStep == 4 && !blending && count == 544);
        ++areaStep;
        return;
    }
    ++batches;
    assert(count > 0 && count % 2 == 0);
    if (!(flags & (GU_TEXTURE_16BIT | GU_COLOR_8888))) {
        const auto *xy = static_cast<const s16 *>(vertices);
        for (int i = 0; i < count; i += 2, xy += 6)
            FillRect(xy[0], xy[1], xy[3], xy[4]);
        return;
    }
    if (trainerSplit) {
        const V *v = static_cast<const V *>(vertices);
        int half = (batches - 1) % 2;
        assert(count == 2 && source == (batches <= 2 ? &world : &top));
        int pixels = (std::abs(stripOffset) * 480 + 128) / 256;
        bool left = (stripOffset > 0) != (half != 0);
        int margin = batches <= 2 ? 0 : 59;
        int start = margin + (left ? -pixels : pixels);
        int end = 480 - margin + (left ? -pixels : pixels);
        assert(v[0].x == (start < 0 ? 0 : start) && v[1].x == (end > 480 ? 480 : end));
        assert(v[0].y == half * 136 && v[1].y == (half + 1) * 136);
        assert(v[0].v == half * 96 && v[1].v == (half + 1) * 96);
        assert(v[0].u >= 0 && v[1].u <= 256 && v[1].u > v[0].u);
        return;
    }
    if (stripHeight) {
        assert(source == &top);
        const V *v = static_cast<const V *>(vertices);
        int offset = stripOffset;
        for (int i = 0; i < count; i += 2, v += 2, offset = -offset) {
            int y = i / 2 * stripHeight, end = y + stripHeight;
            if (end > 192)
                end = 192;
            int pixels = (std::abs(offset) * 480 + 128) / 256;
            assert(v[0].v == y && v[1].v == end);
            assert(v[0].y == y * 272 / 192 && v[1].y == end * 272 / 192);
            assert(v[0].u == (offset > 0 ? offset : 0) && v[1].u == (offset < 0 ? 256 + offset : 256));
            assert(v[0].x == (offset < 0 ? pixels : 0) && v[1].x == (offset > 0 ? 480 - pixels : 480));
            ++topDraws;
            endPoint = v[1];
        }
        return;
    }
    if (checkingRegistration) {
        auto v = static_cast<const V *>(vertices);
        if (source == &arenaImage) {
            assert(count == 2 && activeFilter == requestedFilter);
            assert(v[0].u == 0 && v[0].v == 0 && v[1].u == 340 && v[1].v == 192);
            assert(v[0].x == 0 && v[0].y == 0 && v[1].x == 480 && v[1].y == 272);
            ++topDraws;
            return;
        }
        assert(source == &top && activeFilter == GU_NEAREST);
        for (int i = 0; i < count; i += 2) {
            V a = v[i], b = v[i + 1];
            assert(a.u >= 0 && a.u < b.u && b.u <= 256 && a.v >= 0 && a.v < b.v && b.v <= 192);
            assert(a.x >= 0 && b.x <= 341 && a.y >= 0 && b.y <= 193);
            assert(b.x - a.x == b.u - a.u && b.y - a.y == b.v - a.v);
            if (b.u - a.u == 256)
                assert(a.x == 42 && b.x == 298 && a.v == 16 && b.v == 128);
            if (b.u - a.u <= 8 && a.v == 16)
                assert(b.u <= 8);
            if (b.u - a.u <= 8 && a.v == 112)
                assert(a.u >= 144 && b.u <= 152);
            for (int y = a.y; y < b.y; y++)
                for (int x = a.x; x < b.x; x++) {
                    assert(!page[y][x]);
                    page[y][x] = 1 + a.u + x - a.x + 256 * (a.v + y - a.y);
                }
        }
        return;
    }
    if (source == &world && count == 40) {
        const V *v = static_cast<const V *>(vertices);
        for (int i = 0; i < 20; i++) {
            assert(v[2 * i].v == 10 * i);
            assert(v[2 * i].x == (i % 2 ? 5 : -5));
            if (i)
                assert(v[2 * i].y == v[2 * i - 1].y);
        }
        assert(v[39].v == 192 && v[39].y == 272);
        return;
    }
    assert(count == 2);
    if (!(flags & GU_TEXTURE_16BIT)) {
        ++borders;
        return;
    }
    const V *p = static_cast<const V *>(vertices);
    assert(p[0].u >= 0 && p[0].v >= 0 &&
           p[1].u <=
               ((source == &arenaImage || source == &streaks || (source == &world && sceneStride == 384))
                    ? 384
                    : 256) &&
           p[1].v <= 192);
    assert(p[0].x >= 0 && p[0].y >= 0 && p[1].x <= (source == &world ? 482 : 480) && p[1].y <= 272);
    assert(p[1].x > p[0].x && p[1].y > p[0].y);
    int w = p[1].u - p[0].u, h = p[1].v - p[0].v, dx = p[1].x - p[0].x, dy = p[1].y - p[0].y;
    if (source == &bottom && p[0].x == 463 && p[0].y == 240) {
        assert(p[0].u == 189 && p[1].u == 190 && p[0].v == 154);
        assert(p[1].x == 476 && activeFilter == GU_LINEAR);
        ++greenPadding;
    }
    if (source == &darkness) {
        assert(h == 192 && dy == 272 && p[0].x == weatherEdge);
        assert(!blending && (weatherEdge == 59 ? w == 256 && dx == 362 : w == 1 && dx == 59));
        weatherEdge += dx;
        return;
    }
    if (source == &streaks) {
        assert(!streakDraws++ && w == 340 && h == 192 && dx == 480 && dy == 272);
        return;
    }
    if (bannerEdge >= 0 && source == &top) {
        assert(streakDraws == 1);
        if (bannerEdge)
            bannerEdge += 118;
        assert(p[0].x == bannerEdge);
        if (!bannerEdge)
            assert(p[0].u == 0 && p[1].u >= 104 && dx == ((w * 362 + 128) / 256));
        bannerEdge = p[1].x;
    }
    if (joining) {
        assert(activeFilter == GU_NEAREST && w == dx && h == dy && h == 144);
        assert(p[0].x == nextX);
        if (nextX == 64)
            assert(source == &top && w == 256 && p[0].u == 0);
        else
            assert(source == &sides && w == 43 && p[0].u == (nextX == 21 ? 0 : 65));
        nextX = p[1].x;
        return;
    }
    assert(source != &sides); // Never scale a margin separately.
    if (source == &arenaImage || source == &hud || source == &world || (source == &top && h == 144))
        assert(activeFilter == requestedFilter);
    if (source == &arenaImage) {
        assert(p[0].u == 22 && w == 340 && h == 144 && dx == 480 && dy == 204);
        ++arenaDraws;
        return;
    }
    if (source == &top && h == 144)
        assert(w == 256 && dx == 480);
    if (source == &hud && h == 192) {
        assert(w == 256 && p[0].x == 59 && dx == 362 && dy == 272);
        ++starterDraws;
        return;
    }
    if (source == &hud) {
        assert(w == 256 && h == 72 && dx == 362 && dy == 102);
        assert((!hpBoxes && p[0].x == 0) || (hpBoxes == 1 && p[1].x == 480));
        ++hpBoxes;
        return;
    }
    if (source == &world && sceneStride == 384) {
        assert(topDraws == 1 && starterDraws == 0 && blending);
        assert(w == 340 && h == 192 && dx == 480 && dy == 272);
        ++previewDraws;
        return;
    }
    if (source == &world) {
        assert(dx == 480 && dy == 272 && p[0].x == (blending ? 0 : 2));
        return;
    }
    // Background padding can repeat solid columns, never icon or text pixels.
    if (source == &bottom && w > 4)
        assert(std::abs(dx * h - dy * w) <= w);
    assert(source == &top || source == &bottom);
    ++(source == &top ? topDraws : bottomDraws);
    endPoint = p[1];
}
using u8 = uint8_t;
constexpr int fieldSharpness = 0, displayOffset = 0;
constexpr unsigned VRAM_ENGINE[] = {0x158000, 0x188000}, GU_TEXTURE_32BITF = 128,
                   GU_VERTEX_32BITF = 256, GU_EQUAL = 512;
void sceKernelDcacheWritebackRange(const void *, unsigned) {}
void sceGuDrawBufferList(int, void *, int) {}
void sceGuScissor(int, int, int, int) {}
void sceGuTexFlush() {}
void sceGuTexSync() {}
static int fieldRestores;
void sceGuCopyImage(int, int, int, int w, int h, int sw, void *, int, int, int dw, void *) {
    assert(w == 480 && h == 272 && ((sw == 512 && dw == 480) || (sw == 480 && dw == 512)));
    if (dw == 512)
        ++fieldRestores;
}
void sceGuTexMode(int, int, int, int) {}
void *sceGeEdramGetAddr() {
    return nullptr;
}
void DrawBrightness(unsigned, unsigned, s16, s16) {}
#ifdef PSPOKE_SOULSILVER
#include "../../port/soulsilver-native-assets/renderer/transition.h"
static bool soulSilverWide = true;
#endif
#include "../../port/native-stack-render/fulldex.h"
static void verify(int upper, int lower, int highlights = 0) {
    topDraws = bottomDraws = borders = hpBoxes = arenaDraws = starterDraws = 0;
    FullDex::Canvas{&top, &bottom, requestedFilter}.draw();
    assert(!blending);
    assert(upper == topDraws && lower == bottomDraws && highlights == borders);
    ++frames;
}
int main() {
    using FullDex::Canvas;
    assert(!FullDex::levelPanel());
#ifdef PSPOKE_SOULSILVER
    SSTransition intro;
    auto bitmap = [&](unsigned frame, bool identity = true) {
        assert(!intro.update(frame, 0x10803, 0, 0x89, 0x4887, identity));
        return intro.visible;
    };
    assert(!bitmap(0));
    assert(intro.update(1, 0x10108, 0xc0320c04, 0x80, 0, true));
    assert(bitmap(5) && bitmap(40));
    assert(!bitmap(41, false) && !bitmap(42));
    assert(intro.update(43, 0x10108, 0xc0320c04, 0x80, 0, true));
    assert(!bitmap(60));
    assert(CaptureBlendSupported(0xa0108, 0xc0320d05, 4));
    assert(CaptureBlendSupported(0xa0108, 0xc0320f03, 4));
    assert(!CaptureBlendSupported(0xa0108, 0xc0321103, 4));
    assert(!CaptureBlendSupported(0xa0108, 0xc1320d05, 4));
    assert(!CaptureBlendSupported(0xa0108, 0xc0320d05, 0));
    assert(!CaptureBlendSupported(0x10108, 0xc0320d05, 4));
    verify(1, 1);
    for (int scene : {SSBag, SSMap, SSPair}) {
        SSLayout(scene, 0);
        assert(!Canvas::topOnly() && !FullDexField());
        verify(1, 1);
    }
    SSLayout(SSGear, 0);
    assert(!Canvas::topOnly() && !FullDexField());
    verify(1, 1);
    assert(endPoint.x == 480 && endPoint.y == 226);
    SSLayout(SSPC, 0);
    verify(2, 1);
    SSLayout(SSLaunch, 0);
    verify(0, 2);
    SSLayout(SSBottom, 0);
    verify(0, 1);
    assert(FullDexField());
    FullDexStartMenu();
    assert(!Canvas::topOnly());
    verify(1, 1);
    SSLayout(SSArena, 0);
    SSLayout(SSCommands, 3);
    assert(FullDex::scene == FullDex::Commands && FullDex::selection == 3);
    ++frames;
    SSLayout(SSMoves, -1);
    verify(0, 1);
    soulSilverWide = false;
    SSLayout(SSBag, 0);
    assert(Canvas::topOnly());
    return 0;
#endif
    assert(FullDex::bootPair);
    Canvas{&top, &bottom, GU_LINEAR}.drawPair();
    assert(topDraws == 1 && bottomDraws == 1 && endPoint.x == 480 && endPoint.y == 226);
    FullDex::FullDexBootPair(0);
    assert(!FullDex::bootPair);
    topDraws = bottomDraws = batches = binds = 0;
    for (auto scene : {FullDex::Field, FullDex::Arena, FullDex::Top, FullDex::Starter, FullDex::Party}) {
        FullDex::scene = scene;
        assert(Canvas::topOnly());
    }
    for (auto scene : {FullDex::Pair, FullDex::First, FullDex::Commands, FullDex::Moves, FullDex::Ball,
                       FullDex::YesNo, FullDex::Bottom}) {
        FullDex::scene = scene;
        assert(!Canvas::topOnly());
        FullDexSlice(8, 100);
        assert(Canvas::topOnly());
        FullDexSlice(0, 0);
        assert(!Canvas::topOnly());
    }
    FullDex::scene = FullDex::Top;
    FullDexArena();
    FullDexRegistration();
    FullDexArena();
    assert(!FullDex::battlePanel() && Canvas::topOnly());
    checkingRegistration = true;
    Canvas{&top, &bottom, GU_NEAREST}.joinRegistration();
    FullDex::arenaImage = &arenaImage;
    verify(1, 0);
    FullDex::arenaImage = nullptr;
    for (auto &line : page) {
        for (auto pixel : line)
            assert(pixel != 0);
        assert(line[340] == line[339]);
    }
    for (int x = 0; x <= 340; x++)
        assert(page[192][x] == page[191][x]);
    checkingRegistration = false;
    FullDex::world = &world;
    areaStep = 1;
    Canvas{&top, &bottom, GU_LINEAR, false}.areaField();
    assert(areaStep == 5);
    areaStep = 0;
    FullDex::FullDexPoisonOffset(3);
    FullDex::Canvas{&top, &bottom, GU_LINEAR, false}.crop(&world, 0, 0, 256, 192, 0, 0, 480, 272);
    ++frames;
    assert(FullDex::poisonShift(0) == 0);
    FullDex::world = nullptr;
    batches = binds = 0;
    // Grass strips and trainer halves must cover all 192 rows, including
    // the two-row remainder when the strip height is five.
    for (int height : {2, 5, 96})
        for (int offset = -255; offset <= 255; ++offset) {
            FullDexSlice(height, offset);
            batches = binds = 0;
            stripHeight = offset ? height : 192;
            stripOffset = offset;
            verify((192 + stripHeight - 1) / stripHeight, 0);
            assert(batches == 1 && binds == 1);
            assert(endPoint.y == 272);
        }
    trainerSplit = true;
    FullDex::world = &world;
    for (int offset = -255; offset <= 255; offset++) {
        stripOffset = offset;
        FullDexSlice(96, offset);
        batches = binds = 0;
        verify(0, 0);
        assert(batches == ((std::abs(offset) * 480 + 128) / 256 >= 421 ? 2 : 4));
    }
    trainerSplit = false;
    FullDex::world = nullptr;
    FullDexSlice(0, 0);
    stripHeight = 0;
    short l[192] = {}, r[192] = {};
    for (int i = 10; i < 80; ++i) {
        l[i] = 32;
        r[i] = 224;
    }
    FullDexWindowRows(0, 0, l, r);
    r[30] = 0;
    FullDex::windows[0][0].draw();
    assert(rowRuns == 1);
    for (int i = 0; i < 192; ++i) {
        l[i] = 150 + i % 2;
        r[i] = 60;
    }
    FullDexWindowRows(0, 0, l, r);
    rowRuns = batches = 0;
    FullDex::windows[0][0].draw();
    assert(rowRuns == 384 && batches == 6);
    FullDexWindowRows(0, 0, nullptr, nullptr);
    assert(!FullDex::windows[0][0].active);
    unsigned char bands[192];
    for (int y = 0; y < 192; ++y)
        bands[y] = (y % 64) < 32;
    for (int inside = 0; inside <= 1; ++inside) {
        rowRuns = batches = 0;
        FullDexBands(1, bands, inside);
        FullDex::windows[1][0].draw();
        assert(batches == 1 && rowRuns == 3 && FullDex::windows[1][0].right[0] == 256 * inside);
    }
    FullDexBands(1, nullptr, 0);
    assert(!FullDex::windows[1][0].active);
    assert(FullDexTrainerExitDistance() == 106 && !FullDexVisibleMargin());
    assert(FullDexField());
    verify(1, 0);
    assert(endPoint.x == 480 && endPoint.y == 272);
#ifdef PSPOKE_SOULSILVER
    // Encounter wipes can be a separate layer or baked into the DS image.
    // Neither should inherit the centred dialogue bounds, even on the last tick.
    FullDex::FullDexEncounterFrame();
    verify(1, 0);
    assert(endPoint.x == 480 && endPoint.y == 272);
    FullDexField();
    verify(1, 0);
    assert(endPoint.x == 421);
#endif
    // Map callbacks may stop for several frames at full white.
    for (unsigned white : {0x4010u, 0x401fu, 0x4010u}) {
        Canvas{&top, &bottom, GU_LINEAR, false, white}.draw();
        assert(endPoint.x == 480 && endPoint.y == 272);
        ++frames;
    }
    Canvas{&top, &bottom, GU_LINEAR, false, 0x400f}.draw();
    assert(endPoint.x == 421);
    verify(1, 0); // previous scene must expire
    assert(endPoint.x == 421);
    FullDex::world = &world;
#ifdef PSPOKE_SOULSILVER
    FullDex::FullDexEncounterFrame();
    FullDexField();
    verify(1, 0);
    assert(endPoint.x == 480 && endPoint.y == 272);
#endif
    assert(FullDex::Canvas::fieldScaleFormat() == GU_PSM_8888);
    FullDex::flashMask = &darkness;
    assert(FullDex::Canvas::fieldScaleFormat() == GU_PSM_5650);
    FullDexField();
    verify(1, 0);
    assert(weatherEdge == 480);
#ifdef PSPOKE_SOULSILVER
    // The paused field is scaled once, but the mask must draw on both frames.
    FullDex::reuseMenuWorld = true;
    const int beforeMenu = fieldRestores;
    for (int i = 0; i < 2; ++i) {
        weatherEdge = 0;
        FullDexField();
        FullDexStartMenu();
        verify(1, 0);
        assert(weatherEdge == 480 && fieldRestores == beforeMenu + i);
    }
    FullDex::reuseMenuWorld = false;
#endif
    FullDex::flashMask = nullptr;
    for (int stage : {3, 5, 6, 9, 12, 14}) {
        FullDex::FullDexGymState(stage);
        FullDex::banner = &streaks;
        assert(!FullDex::Canvas::useAreaField(4, 340));
        streakDraws = 0;
        bannerEdge = 0;
        FullDexField();
        verify(2, 0);
        FullDex::banner = nullptr;
        assert(FullDex::Canvas::useAreaField(4, 340));
        assert(bannerEdge == 480);
        bannerEdge = -1;
        assert(endPoint.x == 480);
    }
    FullDex::FullDexGymState(15);
    verify(1, 0);
    assert(endPoint.x == 480);
    {
        const bool oldSingle = single;
        const int oldDisplay = displayMode;
        single = true;
        for (int filter : {0, 1, 3, 4}) {
            displayMode = filter;
            int shift = FullDex::FullDexEliteShift();
            int left = 56 - shift + 16, right = 200 + shift - 16;
            for (int pan = -2; pan <= 2; pan++) {
                assert(left + pan - 96 <= -42 && right - pan + 96 >= 298);
                assert(left + pan + 96 >= 128 && right - pan - 96 <= 128);
            }
            assert(256 + shift <= 298);
        }
        displayMode = 2;
        assert(FullDex::FullDexEliteShift() == 0);
        single = false;
        displayMode = 4;
        assert(FullDex::FullDexEliteShift() == 0);
        single = oldSingle;
        displayMode = oldDisplay;
    }
    // League intros retain their backdrop through the portrait pan,
    // then release it on teardown or if the task stops updating.
    FullDex::FullDexEliteState(0);
    assert(!FullDex::eliteSaved && !FullDex::eliteActive());
    for (int stage = 1; stage <= 13; stage++) {
        FullDex::FullDexEliteState(stage);
        assert(FullDex::eliteActive());
        if (stage == 1)
            FullDex::eliteSaved = true;
        assert(FullDex::eliteSaved);
    }
    FullDex::FullDexEliteState(14);
    assert(!FullDex::eliteSaved && !FullDex::eliteActive());
    FullDex::FullDexEliteState(7);
    frames += 3;
    assert(!FullDex::eliteActive());
    frames -= 3;
    FullDex::FullDexEliteState(-1);
    FullDex::gymState = -1;
    FullDexStartMenu();
    FullDexField();
    verify(1, 0);
    assert(endPoint.x == 480);
    // The anchor is refreshed every frame while a submenu fades.
    FullDexField();
    FullDexStartMenu();
    verify(1, 0);
    assert(endPoint.x == 480);
    FullDexField();
    verify(1, 0);
    assert(endPoint.x == 421);
    assert(FullDexStarter());
    assert(FullDex::starterActive());
    assert(!FullDexFieldActive());
    verify(1, 0);
    assert(endPoint.x == 421);
    FullDex::hud = &hud;
    sceneStride = 384;
    sceneWidth = 340;
    FullDexStarter();
    verify(1, 0);
    assert(previewDraws == 1);
    sceneStride = sceneWidth = 256;
    FullDex::world = nullptr;
    FullDexStarter();
    verify(1, 0);
    assert(previewDraws == 1);
    assert(starterDraws == 1 && endPoint.x == 480);
    FullDex::hud = nullptr;
    FullDex::world = nullptr;
    FullDexPair();
    assert(!CaptureBlendSupported(0xa0108, 0xc0320c04, 4));
    verify(1, 1);
    CaptureHistory history;
    unsigned bank[CaptureHistory::bytes / 4096] = {};
    history.observe(bank);
    assert(!history.valid);
    history.valid = true;
    const unsigned first = history.previous(), second = history.next();
    assert(first + CaptureHistory::bytes <= second);
    history.advance();
    assert(history.previous() == second && history.next() == first);
    history.advance();
    history.observe(bank);
    assert(history.valid && history.previous() == first);
    ++bank[23];
    history.observe(bank);
    assert(!history.valid);
    FullDexSpearPillar();
    assert(CaptureBlendSupported(0xa0108, 0xc0320c04, 4));
    assert(!CaptureBlendSupported(0xa0108, 0xc1320c04, 4)); // raw 3D
    assert(!CaptureBlendSupported(0xa0108, 0xc0320010, 4)); // seed
    assert(!CaptureBlendSupported(0xa0108, 0xc0320c04, 0)); // C unmapped
    assert(!CaptureBlendSupported(0x10108, 0xc0320c04, 4)); // normal display
    verify(1, 1);
    assert(!CaptureBlendSupported(0xa0108, 0xc0320c04, 4));
    FullDexParty();
    verify(2, 0);
    FullDexYesNo();
    verify(1, 1);
    FullDexBall();
    verify(1, 1);
    FullDexBattle(1, 0);
    verify(3, 3, 1);
    FullDex::hud = &hud;
    FullDexArena();
    assert(FullDex::battlePanel() && FullDexVisibleMargin() == 42);
    verify(2, 0);
    assert(hpBoxes == 2 && !arenaDraws);
    FullDexBattleIntro();
    for (unsigned i = 0; i < 12; i++) {
        FullDexArena();
        assert(FullDex::pendingBattleMessage());
        verify(1, 0);
    }
    FullDexArena();
    assert(!FullDex::pendingBattleMessage());
    verify(2, 0);
    FullDex::sides = &sides;
    FullDex::arenaImage = &arenaImage;
    joining = true;
    nextX = 21;
    FullDex::Canvas{&top, &bottom, GU_NEAREST}.joinArena();
    assert(nextX == 363);
    joining = false;
    FullDexArena();
    verify(1, 0);
    assert(arenaDraws == 1);
    for (int k = 2; k <= 3; ++k)
        for (int i = 0; i < 4; ++i) {
            FullDexBattle(k, i);
            FullDexArena();
            verify(2, k == 2 ? 18 : 12, 1);
            assert(hpBoxes == 2 && arenaDraws == 1);
        }
    requestedFilter = GU_NEAREST;
    FullDexBattle(2, 0);
    verify(2, 18, 1);
    assert(hpBoxes == 2 && arenaDraws == 1);
    FullDexBattle(3, -1);
    assert(!FullDex::battlePanel() && !FullDexVisibleMargin());
    verify(0, 1);
    FullDexBottom();
    FullDexBattle(2, 0);
    verify(0, 1);
    assert(greenPadding >= 4);
    single = false;
    assert(!FullDexField() && FullDexTrainerExitDistance() == 40);
    single = true;
    displayMode = 2;
    assert(!FullDexField() && FullDexTrainerExitDistance() == 40);
}
