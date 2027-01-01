// SPDX-License-Identifier: GPL-3.0
// Match FullDex 6ced2c1 frontend/main.cpp appActive using native callbacks.
#pragma pack(push,4)
#include "overlay_manager.h"
#include "battle/battle_input.h"
#include "constants/battle_menu.h"
#pragma pack(pop)
extern const OverlayManagerTemplate gOverlayTemplate_PartyMenu;
extern const OverlayManagerTemplate gApplication_TitleScreen;
extern int ssTitleRendering;
extern BOOL __real_OverlayManager_Run(OverlayManager *);
extern int __real_BattleInput_CheckTouch(BattleInput *);
extern void SSLayout(int scene, int cursor);
#include "../../shared/ss_scenes.h"

BOOL __wrap_OverlayManager_Run(OverlayManager *manager) {
    OverlayFunction run = manager->template.exec;
    // Announce parents first so nested applications take precedence.
#define APP(fn, scene) do { extern int fn(OverlayManager *, int *); \
    if (run == fn) SSLayout(scene, 0); } while (0)
    APP(MainMenuApp_Main, SSLaunch);
    APP(Bag_Main, SSBag);
    APP(native_Bag_Main, SSBag);
    APP(PCBox_Main, SSPC);
    APP(Pokedex_Main, SSPair);
    // Each card runs its own overlay inside the gear. Keep both screens
    // visible when switching cards, including during the parent transition.
    APP(Pokegear_Main, SSGear);
    APP(PokegearMap_Main, SSGear);
    APP(PokegearPhone_Main, SSGear);
    APP(PokegearRadio_Main, SSGear);
    APP(PokegearConfigure_Main, SSGear);
    APP(FlyMap_Main, SSMap);
    APP(OptionsMenu_Main, SSBottom);
    APP(TrainerCard_Main, SSPair);
    APP(TrainerCardMainApp_Main, SSPair);
    APP(PokemonSummary_Main, SSPair);
    APP(native_PokemonSummary_Main, SSPair);
    APP(ChooseStarter_Main, SSPair);
    APP(OakSpeech_Main, SSPair);
    APP(Battle_Main, SSArena);
    if (run == gOverlayTemplate_PartyMenu.exec) SSLayout(SSBottom, 0);
#undef APP
    // The intro and title share an overlay. Scope the renderer to the
    // title callback and preserve the parent state across nested managers.
    if (run != gApplication_TitleScreen.exec)
        return __real_OverlayManager_Run(manager);
    int previous = ssTitleRendering;
    ssTitleRendering = 1;
    BOOL result = __real_OverlayManager_Run(manager);
    ssTitleRendering = previous;
    return result;
}

int __wrap_BattleInput_CheckTouch(BattleInput *input) {
    int x = input->menuCursor.menuX, y = input->menuCursor.menuY;
    int id = input->curMenuId;
    if (id == BATTLE_MENU_5 || id == BATTLE_MENU_6)
        SSLayout(SSFirst, 0);
    else if (id >= BATTLE_MENU_MAIN_INITIAL && id <= BATTLE_MENU_8)
        SSLayout(SSCommands, !y ? 0 : x == 0 ? 1 : x == 1 ? 3 : 2);
    else if (id == BATTLE_MENU_FIGHT)
        SSLayout(SSMoves, y >= 2 ? -1 : 2*y+x);
    else if (id > BATTLE_MENU_0)
        SSLayout(SSPair, 0);
    return __real_BattleInput_CheckTouch(input);
}
