// Exercise PSP transport lifecycle without a radio or network access.
#include <assert.h>
#include <string.h>
#define RADIO_PRODUCT "PSPLT0001"
#define RADIO_PORT 27845
#define RADIO_GROUP "PLATINUM"
enum { PSP_NET_MODULE_COMMON = 1, PSP_NET_MODULE_ADHOC = 2 };
struct productStruct { int type; char product[10], pad[3]; };
static int acquired, failAt, bound, senderPort;
static int start(int step) {
    assert(step == acquired + 1);
    if (step == failAt)
        return -1;
    acquired++;
    return 0;
}
static void stop(int step) {
    assert(step == acquired && !bound);
    acquired--;
}
#define sceUtilityLoadNetModule(id) start(id)
#define sceNetInit(...) start(3)
#define sceNetAdhocInit() start(4)
#define sceNetAdhocctlInit(size, priority, product) ((void)(product), start(5))
#define sceNetAdhocctlConnect(group) start(6)
#define sceWlanGetEtherAddr(addr) (failAt == 7 ? -1 : 0)
#define sceNetAdhocctlDisconnect() stop(6)
#define sceNetAdhocctlTerm() stop(5)
#define sceNetAdhocTerm() stop(4)
#define sceNetTerm() stop(3)
#define sceUtilityUnloadNetModule(id) stop(id)
#define sceWlanGetSwitchState() 1
#define sceNetAdhocctlGetState(p) (*(p) = 1, 0)
#define PSPNativeMemLog(...) ((void)0)
#define sceNetAdhocPdpCreate(mac, port, size, flags) (bound = (port))
#define sceNetAdhocPdpDelete(id, flags) (bound = 0)
static int sceNetAdhocPdpSend(int id, unsigned char *mac, int port, void *data, int size, int t, int nb) {
    assert(id == bound && mac && data && size == 2 && !t && nb);
    senderPort = port;
    return 0;
}
static int sceNetAdhocPdpRecv(int id, unsigned char *mac, unsigned short *port, void *data,
                             int *size, int t, int nb) {
    assert(id == bound && mac && data && *size >= 2 && !t && nb);
    *size = 2;
    *port = senderPort;
    return 0;
}
#include "../../port/native-audio-app/services/pdp_transport.h"

int main(void) {
    PdpTransport net = {.socketId = -1};
    for (failAt = 1; failAt <= 7; failAt++) {
        assert(!pdpStart(&net));
        assert(!acquired && net.stage == 0 && net.socketId == -1);
    }
    failAt = 0;
    for (int mode = 0; mode <= 2; mode++) {
        net.localTest = mode;
        assert(pdpEnabled() && pdpStart(&net) && pdpOnline() && pdpBind(&net));
        assert(bound == RADIO_PORT + (mode == 2));
        unsigned char data[8] = {0};
        pdpSend(&net, net.localMac, data, 2);
        assert(senderPort == RADIO_PORT + (mode == 1));
        assert(pdpReceive(&net, net.localMac, data, sizeof data) == 2);
        senderPort++;
        assert(pdpReceive(&net, net.localMac, data, sizeof data) == 0);
        pdpClose(&net);
        pdpClose(&net);
        assert(!acquired && !bound && net.socketId == -1);
    }
}
