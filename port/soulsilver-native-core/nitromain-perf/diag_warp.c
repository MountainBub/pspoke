/* Diagnostic replays only (make WARP_TO=<mapId>,<x>,<z>): once the player may move, queue the
 * game's own script-warp task to that map/tile, so any map can be tested without walking
 * there. Hooked on PlayerAvatar_UpdateMovement (called cross-object only while the movement
 * gate is open; Field_AppExec is referenced from a template in its own object, so a --wrap on
 * it never binds). Never part of a release link. */
#include <nitro.h>
#include <stdlib.h>
#include <stdio.h>
#include "field_system.h"
#include "field_warp_tasks.h"
#include "player_avatar.h"
#include "map_object.h"
#include "task.h"
#ifdef WARP2_TO
#include "system.h"
#endif

#include "../../shared/memlog.h"
extern void __real_PlayerAvatar_UpdateMovement(PlayerAvatar *avatar);

/* Top-level field task: tick 1 queues the script warp as a child task, tick 2 (after the
 * child chain finished) ends the task. Same shape as the start menu's selection tasks. */
static const char *sWarpSpec;
static BOOL DiagWarpTask(TaskManager *taskman)
{
    static int state;
    if (state == 0) {
        int map, x, z; const char *s = sWarpSpec;
        map = (int)strtol(s, (char **)&s, 10); if (*s == ',') s++;
        x = (int)strtol(s, (char **)&s, 10);   if (*s == ',') s++;
        z = (int)strtol(s, (char **)&s, 10);
        PSPNativeMemLog("[DIAG] warp to map %d (%d,%d)", map, x, z);
        printf("[DIAG] warp to map %d (%d,%d)\n", map, x, z);
        state = 1;
        CallTask_ScriptWarp(taskman, (u32)map, -1, x, z, 1);
        return FALSE;
    }
    printf("[DIAG] warp done at map %d\n", (int)TaskManager_GetFieldSystem(taskman)->location->mapId);
    state = 0;
    return TRUE;
}

#ifndef WARP_AFTER
#define WARP_AFTER 90 /* TEST ONLY (agent-features): WARP_AFTER=<n> delays the warp so GIVE/SET hooks can apply first */
#endif
void __wrap_PlayerAvatar_UpdateMovement(PlayerAvatar *avatar)
{
    static int frames, done;
    if (!done && ++frames == WARP_AFTER) {
        FieldSystem *fieldSystem = MapObject_GetFieldSystem(PlayerAvatar_GetMapObject(avatar));
        done = 1; sWarpSpec = WARP_TO;
        FieldSystem_CreateTask(fieldSystem, DiagWarpTask, NULL);
    }
#ifdef WARP2_TO
    /* TEST ONLY (agent-features): a second warp to WARP2_TO when SELECT is held on a free field frame. */
    else if (done == 1 && (gSystem.heldKeys & PAD_BUTTON_SELECT)) {
        FieldSystem *fieldSystem = MapObject_GetFieldSystem(PlayerAvatar_GetMapObject(avatar));
        done = 2; sWarpSpec = WARP2_TO;
        FieldSystem_CreateTask(fieldSystem, DiagWarpTask, NULL);
    }
#endif
    __real_PlayerAvatar_UpdateMovement(avatar);
}
