/* Diagnostic replays only (make WARP_TO=<mapHeaderId>,<x>,<z>[,<dir>]): once the field has run for
 * 90 frames with no task active, queue the game's own map-change task to that map/tile, so any
 * map can be tested without walking there. Hooked on FieldTask_Run, which field_system.c calls
 * every field frame from another object (so the link-time --wrap binds). Never part of a
 * release link; scripts/platinum.sh links without it. Map ids: the MAP_HEADER_* enum in the
 * decompilation (Oreburgh City = 45, Oreburgh Mine B1F = 198).
 * With UNDERGROUND=1 as well, once the warp is done and the field is idle for another 60 frames, start the
 * Underground entry exactly as the Explorer Kit does (UseExplorerKitInField), so the scenario does not depend
 * on where the kit sits in the save's bag. The comms/save prompts still need A presses from the input script.
 * With GIVE_ITEM=<itemId>:<count> as well, the item is added to the bag when the warp starts (e.g. 93:1, a
 * Heart Scale for the Pastoria move relearner). TEACH_MOVE=<partySlot>:<moveId> puts a move in that Pokemon's
 * first move slot and ALL_BADGES=1 grants the eight badges, e.g. to test Fly (move 19) from the party menu.
 * GIVE_MON=<species>:<level> adds a Pokemon to the party first, so a fresh new-game save can walk into
 * trainers and wild battles. FORCE_WEATHER=<id> makes every map's weather lookup return that
 * OVERWORLD_WEATHER_* value (thunderstorms and other date-dependent weathers on demand). RUN_SCRIPT=<id>
 * starts a map script after the warp (see below). */
#include <nitro.h>
#include <stdlib.h>
#include <stdio.h>
#include "field_task.h"
#include "field/field_system.h"
#if defined(GIVE_UG) || defined(GIVE_ITEM) || defined(TEACH_MOVE) || defined(ALL_BADGES) ||                  \
    defined(GIVE_MON) || defined(FORCE_WEATHER)
#include "bag.h"
#include "heap.h"
#include "party.h"
#include "pokemon.h"
#include "save_player.h"
#include "savedata.h"
#include "trainer_info.h"
#endif
#ifdef GIVE_UG
#include "underground.h"
#endif
#ifdef WARP_UNDERGROUND
#include <nitro/wm.h>
#include "map_object.h"
#endif

#include "../shared/memlog.h"
extern BOOL __real_FieldTask_Run(FieldSystem *fieldSystem);
extern void FieldTask_StartMapChangeFull(FieldTask *task, int mapHeaderID, int warpId, int x, int z, int dir);
#ifdef WARP_UNDERGROUND
/* Declared here rather than via field_map_change.h, whose FieldTask_StartMapChangeFull takes an enum. */
extern struct MapChangeUndergroundContext *MapChangeUndergroundContext_New(FieldSystem *fieldSystem);
extern BOOL FieldTask_MapChangeToUnderground(FieldTask *task);

/* WirelessManager registers this callback after WM initialization succeeds.
 * Only count registrations after the Underground transition has started. */
static BOOL undergroundStarted;
extern WMErrCode __real_WM_SetIndCallback(WMCallbackFunc callback);
WMErrCode __wrap_WM_SetIndCallback(WMCallbackFunc callback) {
    WMErrCode rc = __real_WM_SetIndCallback(callback);
    if (undergroundStarted && callback && rc == WM_ERRCODE_SUCCESS)
        puts("[DIAG] Underground WM initialized");
    return rc;
}
#endif

/* Tick 1 queues the map change as a child task and yields; tick 2 (after the change finished)
 * ends the task. Same shape as the script engine's Warp command. */
static BOOL DiagWarpTask(FieldTask *task) {
    static int state;
    if (state == 0) {
        int map, x, z, dir = 1;
        const char *s = WARP_TO;
        map = (int)strtol(s, (char **)&s, 10);
        if (*s == ',')
            s++;
        x = (int)strtol(s, (char **)&s, 10);
        if (*s == ',')
            s++;
        z = (int)strtol(s, (char **)&s, 10);
        if (*s == ',') {
            s++;
            dir = (int)strtol(s, (char **)&s, 10);
        }
        PSPNativeMemLog("[DIAG] warp to map %d (%d,%d) dir %d", map, x, z, dir);
        printf("[DIAG] warp to map %d (%d,%d) dir %d\n", map, x, z, dir);
#ifdef GIVE_ITEM
        {
            const char *g = GIVE_ITEM;
            int item = (int)strtol(g, (char **)&g, 10), count = 1;
            if (*g == ':') {
                g++;
                count = (int)strtol(g, (char **)&g, 10);
            }
            BOOL added = Bag_TryAddItem(SaveData_GetBag(FieldTask_GetFieldSystem(task)->saveData), item,
                                        count, HEAP_ID_FIELD2);
            printf("[DIAG] give item %d x%d: %s\n", item, count, added ? "added" : "bag full");
        }
#endif
#ifdef GIVE_MON
        {
            const char *m = GIVE_MON;
            int species = (int)strtol(m, (char **)&m, 10), level = 50;
            if (*m == ':') {
                m++;
                level = (int)strtol(m, (char **)&m, 10);
            }
            Pokemon *mon = Pokemon_New(HEAP_ID_FIELD2);
            Pokemon_InitWith(mon, species, level, INIT_IVS_RANDOM, FALSE, 0, OTID_NOT_SHINY, 0);
            BOOL added = Party_AddPokemon(SaveData_GetParty(FieldTask_GetFieldSystem(task)->saveData), mon);
            Heap_Free(mon);
            printf("[DIAG] give species %d level %d: %s\n", species, level, added ? "added" : "party full");
        }
#endif
#ifdef TEACH_MOVE
        {
            const char *t = TEACH_MOVE;
            int slot = (int)strtol(t, (char **)&t, 10), move = 0;
            if (*t == ':') {
                t++;
                move = (int)strtol(t, (char **)&t, 10);
            }
            Pokemon_ResetMoveSlot(Party_GetPokemonBySlotIndex(
                                      SaveData_GetParty(FieldTask_GetFieldSystem(task)->saveData), slot),
                                  move, 0);
            printf("[DIAG] teach move %d to party slot %d\n", move, slot);
        }
#endif
#ifdef GIVE_UG
        /* TEST ONLY: Underground inventory for the trap/sphere menus and the shops: traps 1-4 (Move Trap
         * up/right/ down/left) and five large spheres of each colour. */
        {
            Underground *ug = SaveData_GetUnderground(FieldTask_GetFieldSystem(task)->saveData);
            int t = 0, sp = 0;
            for (int i = 1; i <= 4; i++)
                t += Underground_TryAddTrap(ug, i);
            for (int c = 1; c <= 5; c++)
                for (int k = 0; k < 2; k++)
                    sp += Underground_TryAddSphere(ug, c, 40);
            printf("[DIAG] give underground: %d traps, %d spheres\n", t, sp);
        }
#endif
#ifdef ALL_BADGES
        for (int badge = 0; badge < 8; badge++) {
            TrainerInfo_SetBadge(SaveData_GetTrainerInfo(FieldTask_GetFieldSystem(task)->saveData), badge);
        }
        printf("[DIAG] all badges\n");
#endif
        state = 1;
        FieldTask_StartMapChangeFull(task, map, -1, x, z, dir);
        return FALSE;
    }
    printf("[DIAG] warp done at map %d\n", (int)FieldTask_GetFieldSystem(task)->location->mapHeaderID);
    return TRUE;
}

#ifdef FORCE_WEATHER
/* TEST ONLY: every map's weather lookup returns FORCE_WEATHER (see the header comment). */
int __wrap_FieldSystem_GetWeather(FieldSystem *fieldSystem, int mapHeaderID) {
    (void)fieldSystem;
    (void)mapHeaderID;
    return FORCE_WEATHER;
}
#endif

BOOL __wrap_FieldTask_Run(FieldSystem *fieldSystem) {
    static int frames, done;
    if (!done && !FieldSystem_IsRunningTask(fieldSystem) && ++frames == 90) {
        done = 1;
        FieldSystem_CreateTask(fieldSystem, DiagWarpTask, NULL);
    }
#ifdef WARP_UNDERGROUND
    static int idle;
    if (done && !undergroundStarted && !FieldSystem_IsRunningTask(fieldSystem) && ++idle == 60) {
        undergroundStarted = TRUE;
        printf("[DIAG] entering the Underground\n");
        struct MapChangeUndergroundContext *ctx = MapChangeUndergroundContext_New(fieldSystem);
#ifdef UG_POS
        /* TEST ONLY: arrive at this Underground tile instead of the one under the player's overworld position
         * (destX/destZ are the 5th and 6th ints of MapChangeUndergroundContext). */
        {
            const char *u = UG_POS;
            int ux = (int)strtol(u, (char **)&u, 10), uz = 0;
            if (*u == ',') {
                u++;
                uz = (int)strtol(u, (char **)&u, 10);
            }
            ((int *)ctx)[4] = ux;
            ((int *)ctx)[5] = uz;
            printf("[DIAG] underground arrival at (%d,%d)\n", ux, uz);
        }
#endif
        MapObjectMan_PauseAllMovement(fieldSystem->mapObjMan);
        FieldSystem_CreateTask(fieldSystem, FieldTask_MapChangeToUnderground, ctx);
    }
#endif
#ifdef RUN_SCRIPT
    /* TEST ONLY: RUN_SCRIPT=<id> starts that map script (ScriptEntry position + 1) once the warp has settled,
     * for events that are normally reached through a battle (e.g. 4 on Spear Pillar: Cyrus's summoning
     * cutscene). */
    {
        extern void ScriptManager_Set(FieldSystem * fieldSystem, u16 scriptID, void *object);
        static int settle, ran;
        if (done && !ran && !FieldSystem_IsRunningTask(fieldSystem) && ++settle == 120) {
            ran = 1;
            printf("[DIAG] run script %d\n", RUN_SCRIPT);
            PSPNativeMemLog("[DIAG] run script %d", RUN_SCRIPT);
            ScriptManager_Set(fieldSystem, RUN_SCRIPT, NULL);
        }
    }
#endif
    return __real_FieldTask_Run(fieldSystem);
}
