/* FullDex must ignore the legacy quit combination and reach the frame limit. */
struct ScriptEvent{unsigned first,last,bits;int x,y,down;};
static const struct ScriptEvent script[]={
{2000,2030,PSP_CTRL_LTRIGGER|PSP_CTRL_RTRIGGER|PSP_CTRL_SELECT,-1,-1,0},
};
