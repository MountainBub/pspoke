/* Bag: open with Triangle, A on the Heart Scale, Down Down to CANCEL, then tap the dial centre (DS 128,80);
 * then Close Bag with the dial. Zero-extended MENU_CANCEL used to call 0xFFFFFFFE / read items[0xFFFFFFFE].
 * Recorded on top of newgame-warp.h (new game, then WARP_TO at about frame 11500). */
struct ScriptEvent{unsigned first,last,bits;int x,y,down;};
static const struct ScriptEvent script[]={
#include "newgame-field.inc"
{12100,12103,PSP_CTRL_TRIANGLE,-1,-1,0},
{12160,12163,PSP_CTRL_CIRCLE,-1,-1,0},
{12300,12303,PSP_CTRL_CIRCLE,-1,-1,0},
{12400,12403,PSP_CTRL_DOWN,-1,-1,0},
{12430,12433,PSP_CTRL_DOWN,-1,-1,0},
{12480,12485,0,128,80,1},
{12560,12563,PSP_CTRL_DOWN,-1,-1,0},
{12600,12605,0,128,80,1},
};
