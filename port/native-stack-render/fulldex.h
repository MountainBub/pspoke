// SPDX-License-Identifier: GPL-3.0
// Platinum scene rules and crop coordinates adapted from guilhermeG23/pokemon-fulldex
// 6ced2c1, frontend/main.cpp (ptApp and gen4BattleInput) and frontend/platinum.h.
// Native overlay callbacks replace FuncWatch. Draw directly from the two GE
// textures, with a temporary sprite layer in EDRAM and no CPU readback.
#pragma once
#ifdef PSPOKE_SOULSILVER
#include "../shared/ss_scenes.h"
#endif
#include "scene_rules.h"
namespace FullDex {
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
static bool reuseMenuWorld;
static unsigned menuFrame = ~0u;
#ifdef PSPOKE_SOULSILVER
static unsigned encounterFrame = ~0u;
extern "C" void FullDexEncounterFrame() {
    encounterFrame = frames;
}
#endif
static bool encounterActive() {
#ifdef PSPOKE_SOULSILVER
    return encounterFrame == frames;
#else
    return false;
#endif
}
static bool battlePanel() {
    return stamp == frames &&
           (scene == Arena || scene == First || scene == Commands || (scene == Moves && selection >= 0));
}
static void show(Scene next, int cursor = 0) {
    // Battle bag/party tasks take priority over a parent still checking input.
    if (!acceptScene(scene, next, stamp == frames))
        return;
    stamp = frames;
    scene = next;
    selection = cursor;
}
#include "fulldex_canvas.inc"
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
extern "C" void FullDexFieldChoice() {
    if (soulSilverWide && SingleLayout())
        FullDex::show(FullDex::FieldChoice);
}
extern "C" void SSLayout(int app, int cursor) {
    using namespace FullDex;
    if (!soulSilverWide || !SingleLayout() || displayMode == 2)
        return;
    static const Scene scenes[] = {Launch, Bag, PC, Map, Gear, Pair, Bottom, Arena, First, Commands, Moves};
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
#include "display_capture.h"
#include "capture_adapter.h"
using CaptureHistory = DisplayCapture::History<FullDex::fieldOverlay>;
static bool CaptureBlendSupported(u32 display, u32 capture, unsigned banks) {
    return DisplayCapture::supportsBlend(display, capture, banks) &&
           CaptureAdapter::accepts(capture, spearPillarFrame == frames);
}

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
