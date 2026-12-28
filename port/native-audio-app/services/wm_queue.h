#pragma once
#include <stdlib.h>
typedef struct {
    WMCallbackFunc fn;
    unsigned long long due;
    WMResult r;
} Pending;
/* The game thread submits up to 32 requests. Leave room for one final
 * packet event plus the remaining peer timeouts during a pump. */
enum { REQUEST_LIMIT = 32, PLAYERS = 8 };
static Pending queue[REQUEST_LIMIT + PLAYERS];
static int queued;
static int canPost(WMCallbackFunc fn) {
    return !fn || queued < REQUEST_LIMIT;
}
/* Queue a result for fn, delivered no sooner than ms (and at least one frame) from now. NULL fn: nothing to
 * deliver. */
static WMResult *post(WMCallbackFunc fn, u16 apiid, unsigned ms) {
    static WMResult unused;
    if (!fn) {
        memset(&unused, 0, sizeof unused);
        return &unused;
    }
    if (queued == (int)(sizeof queue / sizeof queue[0])) {
        /* Internal invariant. Public requests and the radio pump both
         * check capacity before committing any state. */
        abort();
    }
    Pending *p = &queue[queued++];
    memset(p, 0, sizeof *p);
    p->fn = fn;
    p->due = now() + (unsigned long long)(ms ? ms : 1) * 1000;
    p->r.base.apiid = apiid;
    p->r.base.errcode = WM_ERRCODE_SUCCESS;
    return &p->r;
}
static WMErrCode done(WMCallbackFunc fn, u16 apiid) {
    if (!canPost(fn))
        return WM_ERRCODE_SEND_QUEUE_FULL;
    post(fn, apiid, 0);
    return WM_ERRCODE_OPERATING;
}
static void drop(u16 apiid) {
    int j = 0;
    for (int i = 0; i < queued; i++)
        if (queue[i].r.base.apiid != apiid)
            queue[j++] = queue[i];
    queued = j;
}
static void dispatchCallbacks(unsigned long long t) {
    for (int i = 0; i < queued;) {
        if (queue[i].due > t) {
            i++;
            continue;
        }
        Pending p = queue[i];
        memmove(&queue[i], &queue[i + 1], (size_t)(queued - i - 1) * sizeof queue[0]);
        queued--;
        p.fn(&p.r); /* may post more; those are due a frame later at the earliest */
    }
}
