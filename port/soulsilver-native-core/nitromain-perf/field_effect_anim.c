// SPDX-License-Identifier: GPL-3.0
// Shared field model animations for the splash and ripple effects.
#include "global.h"
#include "heap.h"

#include <stddef.h>
#include <string.h>

// The field effect owns the animation object, but borrows the resource file
// from the map's effect manager. The existing sub_020698D0 frees this layout.
typedef struct {
    u32 flags;
    fx32 frame;
    void *file;
    void *animation;
    NNSG3dAnmObj *object;
    NNSFndAllocator allocator;
} FieldEffectAnimation;

typedef struct {
    u32 data[3];
    NNSG3dResMdl *model;
    NNSG3dResTex *texture;
} FieldEffectModel;

_Static_assert(sizeof(FieldEffectAnimation) == 0x24, "field animation work size");
_Static_assert(offsetof(FieldEffectAnimation, object) == 0x10, "field animation object offset");

void ov01_021F1A34(const int *manager, FieldEffectAnimation *work, const FieldEffectModel *model,
                   const FieldEffectAnimation *resource, NNSG3dResTex *texture) {
    memset(work, 0, sizeof(*work));
    work->file = resource->file;
    work->animation = NNS_G3dGetAnmByIdx(work->file, 0);
    HeapExp_FndInitAllocator(&work->allocator, *manager, 4);
    work->object = NNS_G3dAllocAnmObj(&work->allocator, work->animation, model->model);
    GF_ASSERT(work->object != NULL);
    // Puddle effects pass no override. The texture-pattern animation must
    // still be able to look up the splash textures and their palettes.
    NNS_G3dAnmObjInit(work->object, work->animation, model->model, texture ? texture : model->texture);
}

void sub_02069998(NNSG3dRenderObj *render, const FieldEffectModel *model, FieldEffectAnimation *work) {
    memset(render, 0, sizeof(*render));
    NNS_G3dRenderObjInit(render, model->model);
    NNS_G3dRenderObjAddAnmObj(render, work->object);
}

enum { FIELD_ANIMATION_FINISHED = 2 };

BOOL sub_020698E8(FieldEffectAnimation *work, fx32 step, BOOL loop) {
    fx32 end = NNS_G3dAnmObjGetNumFrame(work->object);
    work->frame += step;
    BOOL finished = step > 0 ? work->frame >= end : work->frame <= 0;
    if (finished) {
        if (loop)
            work->frame += step > 0 ? -end : end;
        else
            work->frame = step > 0 ? end : 0;
        work->flags |= FIELD_ANIMATION_FINISHED;
    } else {
        work->flags &= ~FIELD_ANIMATION_FINISHED;
    }
    work->object->frame = work->frame;
    return finished;
}

BOOL sub_02069948(const FieldEffectAnimation *work) {
    return (work->flags & FIELD_ANIMATION_FINISHED) != 0;
}
