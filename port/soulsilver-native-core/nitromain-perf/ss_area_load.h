#pragma once
#include "field/area_data.h"

extern unsigned sceKernelGetSystemTimeLow(void);

// Leave time in a 30 FPS update for rendering, sound and field tasks.
// The unsigned difference also works across a timer wrap.
static inline BOOL SSAreaBudgetSpent(u32 start) {
    return start && sceKernelGetSystemTimeLow() - start >= 18000;
}

BOOL SSAreaLoadStep(AreaDataManager *area, void *unkC0, MapPropAnimationManager *anim, void *unkCC, void *unk104,
                    u32 start);
