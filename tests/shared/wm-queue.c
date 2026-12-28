#include <assert.h>
#include <string.h>
typedef unsigned short u16;
typedef void (*WMCallbackFunc)(void *);
typedef struct { struct { u16 apiid, errcode; } base; } WMResult;
typedef int WMErrCode;
enum { WM_ERRCODE_SUCCESS, WM_ERRCODE_OPERATING, WM_ERRCODE_SEND_QUEUE_FULL };
static unsigned clockUs;
static unsigned long long now(void) { return clockUs; }
#include "../../port/native-audio-app/services/wm_queue.h"

static unsigned nextId = 1;
static void receiveInOrder(void *arg) {
    WMResult *r = arg;
    assert(r->base.errcode == WM_ERRCODE_SUCCESS);
    assert(r->base.apiid == nextId);
    ++nextId;
}

static void testBatch(int count) {
    unsigned firstId = nextId;
    for (int i = 0; i < count; ++i)
        assert(done(receiveInOrder, firstId + i) == WM_ERRCODE_OPERATING);
    assert(queued == count && nextId == firstId);
    if (count == 32) {
        assert(done(receiveInOrder, firstId + count) == WM_ERRCODE_SEND_QUEUE_FULL);
        assert(queued == 32);
    }
    dispatchCallbacks(1000);
    assert(!queued && nextId == firstId + count);
    dispatchCallbacks(2000);
    assert(!queued && nextId == firstId + count);
}

static void enqueueFollowUp(void *arg) {
    receiveInOrder(arg);
    // The current request has freed a slot. Radio events precede the follow-up.
    assert(queued == PLAYERS);
    assert(done(receiveInOrder, nextId + PLAYERS) == WM_ERRCODE_OPERATING);
    assert(queued == PLAYERS + 1);
}

static void testEnqueueDuringDispatch(void) {
    unsigned firstId = nextId;
    unsigned followUpId = firstId + REQUEST_LIMIT + PLAYERS;
    for (int i = 0; i < REQUEST_LIMIT - 1; ++i)
        assert(done(receiveInOrder, firstId + i) == WM_ERRCODE_OPERATING);
    assert(canPost(enqueueFollowUp));
    assert(done(enqueueFollowUp, firstId + REQUEST_LIMIT - 1) == WM_ERRCODE_OPERATING);
    assert(!canPost(receiveInOrder) && done(receiveInOrder, 2) == WM_ERRCODE_SEND_QUEUE_FULL);
    assert(done(NULL, 2) == WM_ERRCODE_OPERATING && queued == 32);
    for (int i = 0; i < PLAYERS; ++i)
        post(receiveInOrder, firstId + REQUEST_LIMIT + i, 0);
    dispatchCallbacks(0);
    assert(nextId == firstId);
    clockUs = 1000;
    dispatchCallbacks(clockUs);
    assert(nextId == followUpId && queued == 1);
    clockUs = 1999;
    dispatchCallbacks(clockUs);
    assert(nextId == followUpId && queued == 1);
    clockUs = 2000;
    dispatchCallbacks(clockUs);
    assert(!queued && nextId == followUpId + 1);
    dispatchCallbacks(3000);
    assert(!queued && nextId == followUpId + 1);
}

int main(void) {
    testBatch(31);
    testBatch(32);
    testBatch(32); // All request slots must be reusable after draining.
    testEnqueueDuringDispatch();

    post(receiveInOrder, 5, 20);
    drop(5);
    assert(!queued);
}
