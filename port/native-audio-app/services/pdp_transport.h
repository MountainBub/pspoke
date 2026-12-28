#pragma once
// PSP PDP lifecycle and datagram I/O. No DS packet parsing or WM callbacks.
#include <pspnet.h>
#include <pspnet_adhoc.h>
#include <pspnet_adhocctl.h>
#include <psputility_netmodules.h>
#include <pspwlan.h>

typedef struct {
    int stage, socketId, localTest;
    unsigned char localMac[6];
} PdpTransport;

enum { PDP_CONNECTED = 6 };

static inline int pdpEnabled(void) {
    return sceWlanGetSwitchState() == 1;
}

static inline int pdpOnline(void) {
    int state = 0;
    return sceNetAdhocctlGetState(&state) >= 0 && state == 1;
}

static void pdpClose(PdpTransport *net) {
    if (net->socketId >= 0)
        sceNetAdhocPdpDelete(net->socketId, 0);
    net->socketId = -1;
    if (net->stage >= PDP_CONNECTED)
        sceNetAdhocctlDisconnect();
    if (net->stage >= 5)
        sceNetAdhocctlTerm();
    if (net->stage >= 4)
        sceNetAdhocTerm();
    if (net->stage >= 3)
        sceNetTerm();
    if (net->stage >= 2)
        sceUtilityUnloadNetModule(PSP_NET_MODULE_ADHOC);
    if (net->stage >= 1)
        sceUtilityUnloadNetModule(PSP_NET_MODULE_COMMON);
    net->stage = 0;
}

static int pdpStart(PdpTransport *net) {
    struct productStruct product = {0, RADIO_PRODUCT, {0}};
    int rc;

#define STEP(call)                                                                                           \
    do {                                                                                                     \
        rc = (call);                                                                                         \
        if (rc < 0)                                                                                          \
            goto failed;                                                                                     \
        net->stage++;                                                                                        \
    } while (0)
    STEP(sceUtilityLoadNetModule(PSP_NET_MODULE_COMMON));
    STEP(sceUtilityLoadNetModule(PSP_NET_MODULE_ADHOC));
    STEP(sceNetInit(256 * 1024, 32, 4096, 32, 4096));
    STEP(sceNetAdhocInit());
    STEP(sceNetAdhocctlInit(8192, 32, &product));
    STEP(sceNetAdhocctlConnect(RADIO_GROUP));
#undef STEP
    rc = sceWlanGetEtherAddr(net->localMac);
    if (rc < 0)
        goto failed;
    PSPNativeMemLog("[ADHOC] joining " RADIO_GROUP);
    return 1;
failed:
    PSPNativeMemLog("[ADHOC] init stage %d error %08x", net->stage, rc);
    pdpClose(net);
    return 0;
}

static int pdpBind(PdpTransport *net) {
    if (net->socketId < 0) {
        net->socketId = sceNetAdhocPdpCreate(net->localMac, RADIO_PORT + (net->localTest == 2), 32768, 0);
        if (net->socketId < 0)
            return 0;
        PSPNativeMemLog("[ADHOC] PDP active");
    }
    return 1;
}

static inline void pdpSend(PdpTransport *net, unsigned char *dest, void *data, int size) {
    if (net->socketId >= 0)
        sceNetAdhocPdpSend(net->socketId, dest, RADIO_PORT + (net->localTest == 1), data, size, 0, 1);
}

static inline int pdpReceive(PdpTransport *net, unsigned char *src, void *data, int capacity) {
    unsigned short port;
    if (sceNetAdhocPdpRecv(net->socketId, src, &port, data, &capacity, 0, 1) < 0)
        return -1;
    return port == RADIO_PORT + (net->localTest == 1) ? capacity : 0;
}
