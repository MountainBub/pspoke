/* Local PSP multiplayer. Included by wm.c after the WM callback
 * queue. Only the frame pump dispatches received messages into the game. */
#include <stddef.h>
#include "../../shared/memlog.h"
// Keep the incompatible DS payloads apart at discovery and packet delivery.
#ifdef PSPOKE_SOULSILVER
#define RADIO_PORT 27847
#define RADIO_GROUP "SOULSLVR"
#define RADIO_PRODUCT "PSPSS0001"
#define MAGIC 0x31535350u
#else
#define RADIO_PORT 27845
#define RADIO_GROUP "PLATINUM"
#define RADIO_PRODUCT "PSPLT0001"
#define MAGIC 0x314c5050u
#endif
#include "pdp_transport.h"
#define WINDOW 16
#define WM_GAME_PORT 14
enum { ADVERTISE = 1, JOIN, ACCEPT, PAYLOAD, ACK, LEAVE, KEEPALIVE };
/* PSP little endian, versioned, no pointers or game-memory addresses. */
typedef struct {
    u32 magic, session, token, seq;
    u16 kind, aid, len, channel;
    u8 source[6], target[6], bytes[192];
} Packet;
#define HEADER offsetof(Packet, bytes)
typedef struct {
    u8 mac[6];
    u32 token, rx, tx, acked;
    unsigned long long seen, retry, heartbeat;
    Packet pending[WINDOW];
} Link;
typedef struct {
    WMBssDesc desc;
    u32 session;
    unsigned long long seen;
} Host;
// A game has one WM session. The transport can restart independently.
static PdpTransport transport = {.socketId = -1};
static u8 broadcast[6] = {255, 255, 255, 255, 255, 255};
typedef struct {
    Link links[PLAYERS];
    Host hosts[16];
    WMGameInfo info;
    u16 channel, capacity, myAid;
    u32 session;
    unsigned long long beacon, joinDeadline, joinRetry;
    WMCallbackFunc connectFn, receiveFn;
    void *receiveArg;
    u8 joinData[4];
    int mp, joining;
    unsigned scanIndex;
} RadioSession;
static RadioSession radio;
static u32 nonce(void) {
    static u32 counter;
    return ((u32)now() ^ (++counter * 2654435761u)) | 1u;
}
static void shutdownRadio(void) {
    pdpClose(&transport);
    memset(radio.hosts, 0, sizeof radio.hosts);
    radio.receiveFn = NULL;
    radio.receiveArg = NULL;
}
static const char *radioNotice;
static unsigned long long noticeUntil;
static int configured = -1;
static unsigned long long lossAt, offlineSince;
static int wasOnline;
static void radioLost(const char *reason) {
    if (lossAt)
        return;
    lossAt = now();
    radioNotice = "Communication lost. Local wireless was disconnected.";
    noticeUntil = lossAt + 6000000;
    PSPNativeMemLog("[ADHOC] communication lost: %s", reason);
}
int PSPNativeLinkLost(void) {
    return lossAt != 0;
}
int PSPNativeRoomLost(void) {
    if (!lossAt && !pdpEnabled())
        radioLost("room WLAN off");
    return lossAt != 0;
}
void PSPNativeRoomLeaving(void) {
    radioNotice = "Communication lost. Leaving the wireless area.";
    noticeUntil = now() + 5000000;
    PSPNativeMemLog("[ADHOC] returning from wireless area");
}
int PSPNativeLossTimeout(void) {
    return lossAt && now() - lossAt > 12000000;
}
static void clearRadioLoss(void) {
    lossAt = offlineSince = 0;
    wasOnline = 0;
}
#include "../../shared/config.h"
static int radioConfigured(void) {
    if (configured >= 0)
        return configured;
    int mode = PSPokeLoadConfig(0).wireless;
    transport.localTest = mode > 1 ? mode - 1 : 0;
    return configured = (mode != 0);
}
int PSPNativeWirelessAllowed(void) {
    if (!radioConfigured())
        radioNotice = "Ad hoc disabled. Set adhoc=on in pspoke.cfg.";
    else if (!pdpEnabled())
        radioNotice = "Ad hoc unavailable. Turn on the WLAN switch and try again.";
    else {
        radioNotice = NULL;
        return 1;
    }
    noticeUntil = now() + 4500000;
    return 0;
}
const char *PSPNativeWirelessNotice(void) {
    return now() < noticeUntil ? radioNotice : NULL;
}
static unsigned long long retryAfter;
static void startRadio(void) {
    if (lossAt || transport.stage || !radioConfigured() || !pdpEnabled())
        return;
    retryAfter = now() + 2000000;
    if (!pdpStart(&transport)) {
        memset(radio.hosts, 0, sizeof radio.hosts);
        radio.receiveFn = NULL;
        radio.receiveArg = NULL;
    }
}
static void transmit(u8 *dest, Packet *p) {
    memcpy(p->source, transport.localMac, 6);
    memcpy(p->target, dest, 6);
    pdpSend(&transport, transport.localTest ? broadcast : dest, p, HEADER + p->len);
}
static void control(int i, int kind) {
    Link *l = &radio.links[i];
    Packet p = {MAGIC, radio.session, l->token, l->rx, kind, parent ? i : radio.myAid, 0, 0, {0}, {0}, {0}};
    if (kind == JOIN) {
        p.len = 4;
        memcpy(p.bytes, radio.joinData, 4);
    }
    transmit(l->mac, &p);
}
static void removeLink(int i, int notify) {
    Link *l = &radio.links[i];
    if (!l->token)
        return;
    if (notify) {
        if (parent) {
            WMStartParentCallback *r = &post(parentCallback, WM_APIID_START_PARENT, 0)->parent;
            r->state = WM_STATECODE_DISCONNECTED;
            r->aid = i;
            memcpy(r->macAddress, l->mac, 6);
        } else {
            WMStartConnectCallback *r = &post(radio.connectFn, WM_APIID_START_CONNECT, 0)->connect;
            r->state = WM_STATECODE_DISCONNECTED;
            r->aid = radio.myAid;
        }
    }
    memset(l, 0, sizeof *l);
    if (!i) {
        radio.joining = 0;
        radio.myAid = 0;
        radio.connectFn = NULL;
    }
}
static void leaveRadio(void) {
    for (int i = 0; i < PLAYERS; i++)
        if (radio.links[i].token) {
            control(i, LEAVE);
            removeLink(i, 0);
        }
    radio.mp = radio.joining = radio.myAid = 0;
    radio.session = 0;
    radio.connectFn = NULL;
    drop(WM_APIID_PORT_SEND);
    drop(WM_APIID_START_MP);
}
static void setInfo(const u16 *data, u16 len, u32 ggid, u16 id, u8 attr) {
    radio.info.magicNumber = WM_GAMEINFO_MAGIC_NUMBER;
    radio.info.ver = WM_GAMEINFO_VERSION_NUMBER;
    radio.info.ggid = ggid;
    radio.info.tgid = id;
    radio.info.attribute = attr;
    memset(radio.info.userGameInfo, 0, sizeof radio.info.userGameInfo);
    radio.info.userGameInfoLength = data && len <= sizeof radio.info.userGameInfo ? len : 0;
    if (radio.info.userGameInfoLength)
        memcpy(radio.info.userGameInfo, data, len);
    radio.beacon = 0;
}
static void remember(u8 *mac, Packet *p, unsigned long long t) {
    if (p->len != sizeof radio.info || !p->session || p->channel < 1 || p->channel > 14)
        return;
    WMGameInfo gi;
    memcpy(&gi, p->bytes, sizeof gi);
    if (gi.userGameInfoLength > sizeof gi.userGameInfo || gi.magicNumber != WM_GAMEINFO_MAGIC_NUMBER)
        return;
    int k = 0;
    for (int i = 0; i < 16; i++) {
        if (!memcmp(radio.hosts[i].desc.bssid, mac, 6)) {
            k = i;
            break;
        }
        if (radio.hosts[i].seen < radio.hosts[k].seen)
            k = i;
    }
    Host *h = &radio.hosts[k];
    h->seen = t;
    h->session = p->session;
    WMBssDesc *b = &h->desc;
    memcpy(b->bssid, mac, 6);
    b->channel = p->channel;
    b->rssi = 90;
    b->beaconPeriod = 100;
    b->gameInfo = gi;
    b->gameInfoLength = WM_GAMEINFO_LENGTH_MIN + gi.userGameInfoLength;
    b->length = (offsetof(WMBssDesc, gameInfo) + b->gameInfoLength + 1) / 2;
}
static void scanRadio(WMStartScanCallback *r, const WMScanParam *param) {
    if (!param || !param->scanBuf || transport.socketId < 0)
        return;
    for (int n = 0; n < 16; n++) {
        Host *h = &radio.hosts[radio.scanIndex++ & 15];
        WMBssDesc *b = &h->desc;
        if (!h->seen || now() - h->seen > 650000 || b->channel != param->channel)
            continue;
        if (memcmp(param->bssid, broadcast, 6) && memcmp(b->bssid, param->bssid, 6))
            continue;
        *param->scanBuf = *b;
        r->state = WM_STATECODE_PARENT_FOUND;
        r->linkLevel = WM_LINK_LEVEL_3;
        memcpy(r->macAddress, b->bssid, 6);
        r->gameInfoLength = b->gameInfoLength;
        r->gameInfo = b->gameInfo;
        break;
    }
}
static void connectRadio(WMCallbackFunc fn, const WMBssDesc *b, const u8 *ssid) {
    if (transport.socketId >= 0 && b && ssid && !parent && !radio.links[0].token) {
        for (int i = 0; i < 16; i++)
            if (radio.hosts[i].seen && !memcmp(radio.hosts[i].desc.bssid, b->bssid, 6)) {
                radio.session = radio.hosts[i].session;
                radio.connectFn = fn;
                radio.joining = 1;
                radio.joinDeadline = now() + 4000000;
                radio.joinRetry = 0;
                memcpy(radio.joinData, ssid, 4);
                memcpy(radio.links[0].mac, b->bssid, 6);
                radio.links[0].token = nonce();
                return;
            }
    }
    post(fn, WM_APIID_START_CONNECT, 0)->base.errcode = WM_ERRCODE_FAILED;
}
static void acceptRadio(u8 *mac, Packet *p, unsigned long long t) {
    if (!radio.mp || p->len != 4 || p->aid || memcmp(p->bytes + 1, "DP", 3))
        return;
    int freeId = 0;
    for (int i = 1; i <= radio.capacity; i++) {
        Link *l = &radio.links[i];
        if (!l->token) {
            if (!freeId)
                freeId = i;
            continue;
        }
        if (memcmp(l->mac, mac, 6))
            continue;
        if (l->token == p->token)
            control(i, ACCEPT);
        return;
    }
    if (!freeId || !(radio.info.attribute & WM_ATTR_FLAG_ENTRY) || !parentCallback)
        return;
    Link *l = &radio.links[freeId];
    l->token = p->token;
    l->seen = t;
    memcpy(l->mac, mac, 6);
    WMStartParentCallback cb = {0};
    cb.apiid = WM_APIID_START_PARENT;
    cb.state = WM_STATECODE_CONNECTED;
    cb.aid = freeId;
    memcpy(cb.ssid, p->bytes, 4);
    memcpy(cb.macAddress, mac, 6);
    parentCallback(&cb); // The game may immediately reject an incompatible mode.
    if (l->token)
        control(freeId, ACCEPT);
}
static int sendRadio(const u16 *data, u16 size, u16 dest, u16 port) {
    if (!transport.stage || port != WM_GAME_PORT)
        return 1;
    if (!data || !size || size > 192)
        return 0;
    for (int i = 0; i < PLAYERS; i++) {
        Link *l = &radio.links[i];
        if (l->token && (dest & (1u << i)) && l->tx - l->acked >= WINDOW)
            return 0;
    }
    for (int i = 0; i < PLAYERS; i++) {
        Link *l = &radio.links[i];
        if (!l->token || !(dest & (1u << i)) || radio.joining)
            continue;
        Packet *p = &l->pending[l->tx % WINDOW];
        *p = (Packet){MAGIC, radio.session, l->token, l->tx + 1, PAYLOAD, parent ? i : radio.myAid,
                      size,  0,       {0},      {0},       {0}};
        memcpy(p->bytes, data, size);
        if (l->tx == l->acked)
            l->retry = now() + 100000;
        l->tx++;
        transmit(l->mac, p);
    }
    return 1;
}
static void incoming(u8 *mac, Packet *p, unsigned long long t) {
    if (p->kind == ADVERTISE) {
        remember(mac, p, t);
        return;
    }
    if (!radio.session || p->session != radio.session || !p->token)
        return;
    if (parent && p->kind == JOIN) {
        acceptRadio(mac, p, t);
        return;
    }
    if (!p->aid || p->aid >= PLAYERS)
        return;
    int i = parent ? p->aid : 0;
    Link *l = &radio.links[i];
    if (p->token != l->token || memcmp(mac, l->mac, 6))
        return;
    if (radio.joining) {
        if (p->kind != ACCEPT)
            return;
        radio.joining = 0;
        radio.myAid = p->aid;
        l->seen = t;
        WMStartConnectCallback *r = &post(radio.connectFn, WM_APIID_START_CONNECT, 0)->connect;
        r->state = WM_STATECODE_CONNECTED;
        r->aid = radio.myAid;
        memcpy(r->macAddress, mac, 6);
        return;
    }
    if (!parent && p->aid != radio.myAid)
        return;
    l->seen = t;
    if (p->kind == LEAVE) {
        removeLink(i, 1);
        return;
    }
    if (p->kind == ACK || p->kind == KEEPALIVE) {
        if (p->seq - l->acked <= l->tx - l->acked)
            l->acked = p->seq;
        return;
    }
    if (p->kind != PAYLOAD || !radio.mp || !radio.receiveFn)
        return;
    if (parent ? (p->len != 12 && p->len != 38) : p->len != 192)
        return;
    if (p->seq == l->rx + 1) {
        WMPortRecvCallback cb = {0};
        cb.apiid = WM_APIID_PORT_RECV;
        cb.state = WM_STATECODE_PORT_RECV;
        cb.port = WM_GAME_PORT;
        cb.aid = i;
        cb.myAid = radio.myAid;
        cb.arg = radio.receiveArg;
        cb.data = (u16 *)p->bytes;
        cb.length = p->len;
        cb.seqNo = p->seq;
        memcpy(cb.macAddress, mac, 6);
        l->rx++;
        radio.receiveFn(&cb);
    }
    if (l->token)
        control(i, ACK);
}
static void pumpRadio(unsigned long long t) {
    // A packet can queue one link event. Preserve space for timeouts
    // on the other links and drain outstanding events before polling again.
    if (!initialized || queued > REQUEST_LIMIT)
        return;
    // WM may have initialized while the physical switch was down.
    // Reopen the transport without requiring another WM_Init.
    if (transport.stage != PDP_CONNECTED) {
        if (!lossAt && t >= retryAfter) {
            retryAfter = t + 250000;
            startRadio();
        }
        return;
    }
    if (!pdpEnabled()) {
        radioLost("WLAN off");
        if (radio.joining)
            post(radio.connectFn, WM_APIID_START_CONNECT, 0)->base.errcode = WM_ERRCODE_FAILED;
        for (int i = 0; i < PLAYERS; i++)
            if (radio.links[i].token)
                removeLink(i, !radio.joining);
        WMCallbackFunc receiver = radio.receiveFn;
        void *arg = radio.receiveArg;
        shutdownRadio();
        radio.receiveFn = receiver;
        radio.receiveArg = arg;
        retryAfter = t + 250000;
        PSPNativeMemLog("[ADHOC] WLAN switched off");
        return;
    }
    // A dropped WLAN must also expire outstanding joins and established links.
    if (!pdpOnline()) {
        if (wasOnline && !offlineSince)
            offlineSince = t;
        if (offlineSince && t - offlineSince >= 2000000)
            radioLost("network down");
        if (radio.joining && t >= radio.joinDeadline) {
            post(radio.connectFn, WM_APIID_START_CONNECT, 0)->base.errcode = WM_ERRCODE_FAILED;
            removeLink(0, 0);
        }
        if (!radio.joining)
            for (int i = 0; i < PLAYERS; i++) {
                if (radio.links[i].token && t - radio.links[i].seen > 6000000)
                    removeLink(i, 1);
            }
        return;
    }
    offlineSince = 0;
    wasOnline = 1;
    if (!pdpBind(&transport))
        return;
    for (int n = 0; n < 48 && queued <= REQUEST_LIMIT; n++) {
        Packet p;
        u8 src[6];
        int size = pdpReceive(&transport, src, &p, sizeof p);
        if (size < 0)
            break;
        if (size < (int)HEADER || p.magic != MAGIC ||
            p.len > sizeof p.bytes || size != (int)(HEADER + p.len) || !memcmp(p.source, transport.localMac, 6))
            continue;
        if (memcmp(p.target, p.kind == ADVERTISE ? broadcast : transport.localMac, 6))
            continue;
        // Same-host PPSSPP can label loopback broadcasts with the receiver MAC.
        if (transport.localTest)
            memcpy(src, p.source, 6);
        else if (memcmp(src, p.source, 6))
            continue;
        incoming(src, &p, t);
    }
    if (parent && t >= radio.beacon) {
        Packet p = {MAGIC, radio.session, 0, 0, ADVERTISE, 0, sizeof radio.info, radio.channel, {0}, {0}, {0}};
        memcpy(p.bytes, &radio.info, sizeof radio.info);
        transmit(broadcast, &p);
        radio.beacon = t + 100000;
    }
    if (radio.joining) {
        if (t >= radio.joinDeadline) {
            post(radio.connectFn, WM_APIID_START_CONNECT, 0)->base.errcode = WM_ERRCODE_FAILED;
            removeLink(0, 0);
        } else if (t >= radio.joinRetry) {
            control(0, JOIN);
            radio.joinRetry = t + 150000;
        }
        return;
    }
    for (int i = 0; i < PLAYERS; i++) {
        Link *l = &radio.links[i];
        if (!l->token)
            continue;
        if (t - l->seen > 6000000) {
            radioLost("peer timeout");
            removeLink(i, 1);
            continue;
        }
        if (t >= l->heartbeat) {
            control(i, KEEPALIVE);
            l->heartbeat = t + 500000;
        }
        if (l->tx != l->acked && t >= l->retry) {
            for (u32 j = l->acked; j != l->tx; j++)
                transmit(l->mac, &l->pending[j % WINDOW]);
            l->retry = t + 100000;
        }
    }
}
