#include <nitro.h>
#include <nitro/wm.h>
#include <pspkernel.h>
#include <stdio.h>
#include <string.h>
/* WM callbacks are delivered on the game thread between frames.
 * With adhoc=on, local game sessions use the PSP PDP transport.
 * DCF and Nintendo Wi-Fi Connection remain unsupported. */
typedef union {
    WMCallback base;
    WMStartParentCallback parent;
    WMStartScanCallback scan;
    WMStartConnectCallback connect;
    WMStartMPCallback mp;
    WMMeasureChannelCallback measure;
    WMPortSendCallback send;
} WMResult;
static WMStatus status;
static BOOL initialized, parent;
static WMCallbackFunc parentCallback;
static unsigned long long nextBeacon;
static u16 beaconMs = 200, tgid;
static unsigned long long now(void) {
    return sceKernelGetSystemTimeWide();
}
#include "wm_queue.h"
#include "adhoc.h"
void PSPNativeWMPump(void) {
    unsigned long long t = now();
    pumpRadio(t);
    dispatchCallbacks(t);
    if (parent && parentCallback && t >= nextBeacon) {
        WMStartParentCallback b;
        memset(&b, 0, sizeof b);
        b.apiid = WM_APIID_START_PARENT;
        b.errcode = WM_ERRCODE_SUCCESS;
        b.state = WM_STATECODE_BEACON_SENT;
        nextBeacon = t + (unsigned long long)beaconMs * 1000;
        parentCallback(&b);
    }
}
static void stop(void) {
    leaveRadio();
    drop(WM_APIID_START_CONNECT);
    drop(WM_APIID_START_PARENT);
    parent = FALSE;
    parentCallback = NULL;
    drop(WM_APIID_START_SCAN);
}

WMErrCode WM_Init(void *buf, u16 dma) {
    startRadio();
    (void)buf;
    (void)dma;
    initialized = TRUE;
    return WM_ERRCODE_SUCCESS;
}
WMErrCode WM_Initialize(void *buf, WMCallbackFunc fn, u16 dma) {
    if (!canPost(fn))
        return WM_ERRCODE_SEND_QUEUE_FULL;
    startRadio();
    (void)buf;
    (void)dma;
    initialized = TRUE;
    return done(fn, WM_APIID_INITIALIZE);
}
WMErrCode WM_InitializeForListening(void *buf, WMCallbackFunc fn, u16 dma, BOOL blink) {
    (void)blink;
    return WM_Initialize(buf, fn, dma);
}
WMErrCode WM_Finish(void) {
    stop();
    shutdownRadio();
    clearRadioLoss();
    queued = 0;
    initialized = FALSE;
    return WM_ERRCODE_SUCCESS;
}
WMErrCode WM_Enable(WMCallbackFunc fn) {
    return done(fn, WM_APIID_ENABLE);
}
WMErrCode WM_Disable(WMCallbackFunc fn) {
    return done(fn, WM_APIID_DISABLE);
}
WMErrCode WM_PowerOn(WMCallbackFunc fn) {
    return done(fn, WM_APIID_POWER_ON);
}
WMErrCode WM_PowerOff(WMCallbackFunc fn) {
    return done(fn, WM_APIID_POWER_OFF);
}
WMErrCode WM_Reset(WMCallbackFunc fn) {
    if (!canPost(fn))
        return WM_ERRCODE_SEND_QUEUE_FULL;
    stop();
    return done(fn, WM_APIID_RESET);
}
WMErrCode WM_End(WMCallbackFunc fn) {
    if (!canPost(fn))
        return WM_ERRCODE_SEND_QUEUE_FULL;
    stop();
    shutdownRadio();
    clearRadioLoss();
    initialized = FALSE;
    return done(fn, WM_APIID_END);
}
WMErrCode WM_SetIndCallback(WMCallbackFunc fn) {
    (void)fn;
    return WM_ERRCODE_SUCCESS;
}
WMErrCode WM_SetPortCallback(u16 port, WMCallbackFunc fn, void *arg) {
    if (port == WM_GAME_PORT) {
        radio.receiveFn = fn;
        radio.receiveArg = arg;
    }
    return WM_ERRCODE_SUCCESS;
}
WMErrCode WM_SetLifeTime(WMCallbackFunc fn, u16 table, u16 cam, u16 frame, u16 period) {
    (void)table;
    (void)cam;
    (void)frame;
    (void)period;
    return done(fn, WM_APIID_SET_LIFETIME);
}
WMErrCode WM_SetParentParameter(WMCallbackFunc fn, const WMParentParam *p) {
    if (!canPost(fn))
        return WM_ERRCODE_SEND_QUEUE_FULL;
    if (!p)
        return WM_ERRCODE_FAILED;
    if (p->beaconPeriod)
        beaconMs = p->beaconPeriod;
    radio.channel = p->channel;
    radio.capacity = p->maxEntry < PLAYERS ? p->maxEntry : PLAYERS - 1;
    radio.info.parentMaxSize = p->parentMaxSize;
    radio.info.childMaxSize = p->childMaxSize;
    setInfo(p->userGameInfo, p->userGameInfoLength, p->ggid, p->tgid, p->entryFlag ? WM_ATTR_FLAG_ENTRY : 0);
    return done(fn, WM_APIID_SET_P_PARAM);
}
WMErrCode WM_SetGameInfo(WMCallbackFunc fn, const u16 *data, u16 size, u32 ggid, u16 id, u8 attr) {
    if (!canPost(fn))
        return WM_ERRCODE_SEND_QUEUE_FULL;
    setInfo(data, size, ggid, id, attr);
    return done(fn, WM_APIID_SET_GAMEINFO);
}
WMErrCode WM_SetEntry(WMCallbackFunc fn, BOOL enabled) {
    if (!canPost(fn))
        return WM_ERRCODE_SEND_QUEUE_FULL;
    if (enabled)
        radio.info.attribute |= WM_ATTR_FLAG_ENTRY;
    else
        radio.info.attribute &= ~WM_ATTR_FLAG_ENTRY;
    radio.beacon = 0;
    return done(fn, WM_APIID_SET_ENTRY);
}
WMErrCode WM_SetBeaconIndication(WMCallbackFunc fn, u16 flag) {
    (void)flag;
    return done(fn, WM_APIID_SET_BEACON_IND);
}
WMErrCode WM_StartParent(WMCallbackFunc fn) {
    if (!canPost(fn))
        return WM_ERRCODE_SEND_QUEUE_FULL;
    WMResult *r = post(fn, WM_APIID_START_PARENT, 0);
    r->parent.state = WM_STATECODE_PARENT_START;
    radio.session = nonce();
    radio.beacon = 0;
    parent = TRUE;
    parentCallback = fn;
    nextBeacon = now() + (unsigned long long)beaconMs * 1000;
    return WM_ERRCODE_OPERATING;
}
WMErrCode WM_EndParent(WMCallbackFunc fn) {
    if (!canPost(fn))
        return WM_ERRCODE_SEND_QUEUE_FULL;
    stop();
    return done(fn, WM_APIID_END_PARENT);
}
WMErrCode WM_StartMP(WMCallbackFunc fn, u16 *recv, u16 recvSize, u16 *send, u16 sendSize, u16 freq) {
    if (!canPost(fn))
        return WM_ERRCODE_SEND_QUEUE_FULL;
    radio.mp = 1;
    (void)recvSize;
    (void)send;
    (void)sendSize;
    (void)freq;
    WMResult *r = post(fn, WM_APIID_START_MP, 0);
    r->mp.state = WM_STATECODE_MP_START;
    r->mp.recvBuf = (WMMpRecvBuf *)recv;
    return WM_ERRCODE_OPERATING;
}
WMErrCode WM_StartMPEx(WMCallbackFunc fn, u16 *recv, u16 recvSize, u16 *send, u16 sendSize, u16 freq,
                       u16 retry, BOOL minPoll, BOOL single, BOOL fixFreq, BOOL ignoreFatal) {
    (void)retry;
    (void)minPoll;
    (void)single;
    (void)fixFreq;
    (void)ignoreFatal;
    return WM_StartMP(fn, recv, recvSize, send, sendSize, freq);
}
WMErrCode WM_EndMP(WMCallbackFunc fn) {
    if (!canPost(fn))
        return WM_ERRCODE_SEND_QUEUE_FULL;
    radio.mp = 0;
    return done(fn, WM_APIID_END_MP);
}
/* The transport owns a copy until acknowledged. Backpressure leaves the game buffer untouched. */
WMErrCode WM_SetMPDataToPortEx(WMCallbackFunc fn, void *arg, const u16 *data, u16 size, u16 dest, u16 port,
                               u16 prio) {
    if (!canPost(fn))
        return WM_ERRCODE_SEND_QUEUE_FULL;
    if (!sendRadio(data, size, dest, port))
        return WM_ERRCODE_SEND_QUEUE_FULL;
    (void)prio;
    WMResult *r = post(fn, WM_APIID_PORT_SEND, 0);
    r->send.state = WM_STATECODE_PORT_SEND;
    r->send.port = port;
    r->send.destBitmap = dest;
    r->send.data = data;
    r->send.size = size;
    r->send.callback = fn;
    r->send.arg = arg;
    return WM_ERRCODE_OPERATING;
}
WMMpRecvData *WM_ReadMPData(const WMMpRecvHeader *header, u16 aid) {
    (void)header;
    (void)aid;
    return NULL;
}
WMErrCode WM_StartScan(WMCallbackFunc fn, const WMScanParam *param) {
    if (!canPost(fn))
        return WM_ERRCODE_SEND_QUEUE_FULL;
    WMResult *r = post(fn, WM_APIID_START_SCAN, param && param->maxChannelTime ? param->maxChannelTime : 20);
    r->scan.state = WM_STATECODE_PARENT_NOT_FOUND;
    r->scan.channel = param ? param->channel : 1;
    scanRadio(&r->scan, param);
    return WM_ERRCODE_OPERATING;
}
WMErrCode WM_EndScan(WMCallbackFunc fn) {
    if (!canPost(fn))
        return WM_ERRCODE_SEND_QUEUE_FULL;
    drop(WM_APIID_START_SCAN);
    return done(fn, WM_APIID_END_SCAN);
}

WMErrCode WM_StartConnectEx(WMCallbackFunc fn, const WMBssDesc *bss, const u8 *ssid, BOOL powerSave,
                            u16 auth) {
    if (!canPost(fn))
        return WM_ERRCODE_SEND_QUEUE_FULL;
    (void)powerSave;
    (void)auth;
    connectRadio(fn, bss, ssid);
    return WM_ERRCODE_OPERATING;
}
WMErrCode WM_Disconnect(WMCallbackFunc fn, u16 aid) {
    if (!canPost(fn))
        return WM_ERRCODE_SEND_QUEUE_FULL;
    if (!parent)
        aid = 0;
    if (aid < PLAYERS && radio.links[aid].token) {
        control(aid, LEAVE);
        removeLink(aid, 0);
    }
    return done(fn, WM_APIID_DISCONNECT);
}
WMErrCode WM_MeasureChannel(WMCallbackFunc fn, u16 cca, u16 ed, u16 measuredChannel, u16 ms) {
    if (!canPost(fn))
        return WM_ERRCODE_SEND_QUEUE_FULL;
    (void)cca;
    (void)ed;
    WMResult *r = post(fn, WM_APIID_MEASURE_CHANNEL, ms);
    r->measure.channel = measuredChannel;
    r->measure.ccaBusyRatio = 0;
    return WM_ERRCODE_OPERATING;
}
/* Channels 1, 7 and 13, as a DS reports them; 0x8000 is the SDK's "not initialized". */
u16 WM_GetAllowedChannel(void) {
    return initialized ? 0x1041 : 0x8000;
}
WMLinkLevel WM_GetLinkLevel(void) {
    return transport.socketId >= 0 ? WM_LINK_LEVEL_3 : WM_LINK_LEVEL_0;
}
u16 WM_GetDispersionScanPeriod(void) {
    return 40;
}
u16 WM_GetDispersionBeaconPeriod(void) {
    return 200;
}
u16 WM_GetNextTgid(void) {
    return ++tgid;
}
const WMStatus *WMi_GetStatusAddress(void) {
    return &status;
}
/* Wi-Fi (access points) only: online play is not ported. */
WMErrCode WM_StartScanEx(WMCallbackFunc fn, const WMScanExParam *param) {
    (void)fn;
    (void)param;
    return WM_ERRCODE_FAILED;
}
WMErrCode WM_StartDCF(WMCallbackFunc fn, WMDcfRecvBuf *recv, u16 size) {
    (void)fn;
    (void)recv;
    (void)size;
    return WM_ERRCODE_FAILED;
}
WMErrCode WM_SetWEPKeyEx(WMCallbackFunc fn, u16 mode, u16 id, const u8 *key) {
    (void)fn;
    (void)mode;
    (void)id;
    (void)key;
    return WM_ERRCODE_FAILED;
}

/* Keep the host available through a complete Underground scan and join. */
int PSPNativeUndergroundHostFrames(void) {
    return transport.stage == PDP_CONNECTED ? 125 : 20;
}
