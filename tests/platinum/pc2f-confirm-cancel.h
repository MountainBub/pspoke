/* Oreburgh Pokemon Center 2F Colosseum (WARP_TO=49,12,5,0 GIVE_MON=25:50): Single Battle > Standard Cup >
 * CANCEL with A must return to the cup list (it used to take the default branch).
 * Recorded on top of newgame-warp.h (new game, then WARP_TO at about frame 11500). */
struct ScriptEvent{unsigned first,last,bits;int x,y,down;};
static const struct ScriptEvent script[]={
#include "newgame-field.inc"
{12100,12103,PSP_CTRL_CIRCLE,-1,-1,0},
{12180,12183,PSP_CTRL_CIRCLE,-1,-1,0},
{12260,12263,PSP_CTRL_CIRCLE,-1,-1,0},
{12340,12343,PSP_CTRL_CIRCLE,-1,-1,0},
{12460,12463,PSP_CTRL_DOWN,-1,-1,0},
{12500,12503,PSP_CTRL_CIRCLE,-1,-1,0},
{12600,12603,PSP_CTRL_DOWN,-1,-1,0},
{12630,12633,PSP_CTRL_DOWN,-1,-1,0},
{12680,12683,PSP_CTRL_CIRCLE,-1,-1,0},
{12800,12803,PSP_CTRL_CROSS,-1,-1,0},
};
