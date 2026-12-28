// Exercise production WM requests and the real queue without a PSP radio.
#include <assert.h>
#include <string.h>
typedef unsigned short u16;
typedef int BOOL, WMErrCode;
typedef void (*WMCallbackFunc)(void *);
enum { FALSE, TRUE, WM_ERRCODE_SUCCESS, WM_ERRCODE_OPERATING, WM_ERRCODE_SEND_QUEUE_FULL };
enum { WM_APIID_SET_ENTRY, WM_APIID_START_PARENT, WM_APIID_RESET, WM_APIID_PORT_SEND, FILLER };
enum { WM_APIID_START_CONNECT = FILLER + 1, WM_APIID_START_SCAN };
enum { WM_ATTR_FLAG_ENTRY = 1, WM_STATECODE_PARENT_START, WM_STATECODE_PORT_SEND };
typedef struct {
    struct { u16 apiid, errcode; } base;
    struct { u16 state; } parent;
    struct {
        u16 state, port, destBitmap, size;
        const u16 *data;
        WMCallbackFunc callback;
        void *arg;
    } send;
} WMResult;

static unsigned long long now(void) { return 0; }
#include "../../port/native-audio-app/services/wm_queue.h"

static struct {
    struct { unsigned attribute; } info;
    unsigned beacon, session;
} radio;
static BOOL parent;
static WMCallbackFunc parentCallback;
static unsigned long long nextBeacon;
static u16 beaconMs = 200;
static unsigned stops, sends, nonces, delivered[FILLER + 1];
static int writable;
static unsigned nonce(void) { return ++nonces; }
static void leaveRadio(void) { ++stops; }
static int sendRadio(const u16 *data, u16 size, u16 dest, u16 port) {
    assert(data && size == sizeof(*data) && dest == 2 && port == 3);
    ++sends;
    return writable;
}
#include "wm-requests.inc"

static void receive(void *arg) {
    WMResult *r = arg;
    assert(r->base.apiid <= FILLER && r->base.errcode == WM_ERRCODE_SUCCESS);
    ++delivered[r->base.apiid];
}

int main(void) {
    u16 data = 42;
    radio.beacon = 7;
    for (int i = 0; i < REQUEST_LIMIT; ++i)
        assert(done(receive, FILLER) == WM_ERRCODE_OPERATING);

    assert(WM_SetEntry(receive, TRUE) == WM_ERRCODE_SEND_QUEUE_FULL);
    assert(WM_StartParent(receive) == WM_ERRCODE_SEND_QUEUE_FULL);
    assert(WM_Reset(receive) == WM_ERRCODE_SEND_QUEUE_FULL);
    assert(WM_SetMPDataToPortEx(receive, NULL, &data, sizeof data, 2, 3, 0) == WM_ERRCODE_SEND_QUEUE_FULL);
    assert(!radio.info.attribute && radio.beacon == 7 && !radio.session);
    assert(!parent && !parentCallback && !nextBeacon && !nonces && !stops && !sends);
    assert(queued == REQUEST_LIMIT);
    dispatchCallbacks(1000);
    assert(!queued && delivered[FILLER] == REQUEST_LIMIT);

    // Radio backpressure must leave every callback slot available.
    assert(WM_SetMPDataToPortEx(receive, NULL, &data, sizeof data, 2, 3, 0) == WM_ERRCODE_SEND_QUEUE_FULL);
    assert(sends == 1 && !queued);
    writable = 1;
    assert(WM_SetEntry(receive, TRUE) == WM_ERRCODE_OPERATING);
    assert(radio.info.attribute == WM_ATTR_FLAG_ENTRY && !radio.beacon);
    assert(WM_StartParent(receive) == WM_ERRCODE_OPERATING);
    assert(parent && parentCallback == receive && radio.session == 1 && nextBeacon == 200000);
    assert(WM_SetMPDataToPortEx(receive, NULL, &data, sizeof data, 2, 3, 0) == WM_ERRCODE_OPERATING);
    assert(sends == 2 && data == 42);
    dispatchCallbacks(1000);
    assert(WM_Reset(receive) == WM_ERRCODE_OPERATING && stops == 1);
    assert(!parent && !parentCallback);
    dispatchCallbacks(1000);
    dispatchCallbacks(2000);
    assert(!queued);
    for (int i = 0; i < FILLER; ++i)
        assert(delivered[i] == 1);
}
