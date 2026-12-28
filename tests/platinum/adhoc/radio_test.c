#include "../../../port/shared/memlog.h"
#include <pspnet_adhocctl.h>
#include <pspwlan.h>
#include <nitro.h>
#include <nitro/wm.h>
#include <pspkernel.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
PSP_MODULE_INFO("Platinum radio test",0,1,0);
PSP_MAIN_THREAD_ATTR(PSP_THREAD_ATTR_USER);
PSP_HEAP_SIZE_KB(1024);
extern void PSPNativeWMPump(void);
void PSPNativeMemLog(const char *fmt,...){
 FILE *f=fopen("result.txt","a");if(!f)return;
 va_list ap;va_start(ap,fmt);vfprintf(f,fmt,ap);va_end(ap);fputc('\n',f);fclose(f);
}
static int host,ready,found,sent,received,bad,connected;
static WMBssDesc bss;
static WMScanParam scan;
static u16 payload[96];
static void rx(void *v){
 WMPortRecvCallback *c=v;
 if(c->state!=WM_STATECODE_PORT_RECV)return;
 if(c->length!=(host?12:192) || c->aid!=(host?1:0) || c->data[0]!=received)bad++;
 received++;
 if(received==1||received==100)PSPNativeMemLog("rx=%d bad=%d",received,bad);
}
static void cb(void *v){
 WMCallback *c=v;
 if(c->errcode){PSPNativeMemLog("err %d %d",c->apiid,c->errcode);return;}
 switch(c->apiid){
 case WM_APIID_START_SCAN:
  if(((WMStartScanCallback*)v)->state==WM_STATECODE_PARENT_FOUND && bss.gameInfo.ggid==0x12345){
   found=1;PSPNativeMemLog("found");WM_EndScan(cb);
  }else WM_StartScan(cb,&scan);
  break;
 case WM_APIID_END_SCAN:WM_StartConnectEx(cb,&bss,(u8*)"\1DP",1,0);break;
 case WM_APIID_START_PARENT:
  if(((WMStartParentCallback*)v)->state==WM_STATECODE_PARENT_START)WM_StartMP(cb,NULL,0,NULL,0,1);
  if(((WMStartParentCallback*)v)->state==WM_STATECODE_CONNECTED){connected=1;PSPNativeMemLog("joined");}
  break;
 case WM_APIID_START_CONNECT:
  if(((WMStartConnectCallback*)v)->state==WM_STATECODE_CONNECTED){connected=1;PSPNativeMemLog("joined");WM_StartMP(cb,NULL,0,NULL,0,1);}
  break;
 case WM_APIID_START_MP:ready=1;break;
 }
}
int main(void){
 FILE *f=fopen("host.txt","r");host=!!f;if(f)fclose(f);
 PSPNativeMemLog("start %d",host);
 WM_Initialize(NULL,cb,2);WM_SetPortCallback(14,rx,NULL);
 if(host){
  WMParentParam pp={0};pp.channel=1;pp.ggid=0x12345;pp.entryFlag=1;pp.maxEntry=7;pp.parentMaxSize=192;pp.childMaxSize=12;
  WM_SetParentParameter(cb,&pp);WM_StartParent(cb);
 }else{
  scan.channel=1;scan.scanBuf=&bss;memset(scan.bssid,255,6);WM_StartScan(cb,&scan);
 }
 for(int n=0;n<1800;n++){
  PSPNativeWMPump();
  if(ready && connected && sent<100){
   payload[0]=sent;
   if(WM_SetMPDataToPortEx(cb,NULL,payload,host?192:12,65535,14,0)==WM_ERRCODE_OPERATING)sent++;
  }
  if(received>=100 && sent==100){for(int j=0;j<30;j++){PSPNativeWMPump();sceKernelDelayThread(15000);}break;}
  sceKernelDelayThread(16666);
 }
 PSPNativeMemLog("finished tx=%d rx=%d bad=%d",sent,received,bad);
 WM_Finish();sceKernelExitGame();return 0;
}
