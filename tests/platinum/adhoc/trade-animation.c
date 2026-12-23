/* Test-only FullDex replay. Link as diag_double.c with DOUBLE_SING=1,
 * scripted A presses, two isolated saves and host.txt on the leader.
 * Exercises the real cutscene with local party members after link sync.
 * No trade selection, party exchange or save writes are requested. */
extern void CommInfo_SendPlayerInfo(void);extern int CommInfo_CountReceived(void);
#include <nitro.h>
#include <stdio.h>
#include "field_task.h"
#include "field_system.h"
#include "field_battle_data_transfer.h"
#include "comm_manager.h"
#include "communication_system.h"
#include "unk_02033200.h"
#include "unk_020363E8.h"
#include "wireless_manager.h"
extern BOOL sub_02032DC4(int),CommInfo_ServerSendArray(void),CommInfo_IsDataFinishedReading(void);
extern void PSPNativeMemLog(const char*,...);
extern BOOL __real_FieldTask_Run(FieldSystem*);
extern void __real_Trainer_Encounter(FieldBattleDTO*,const SaveData*,enum HeapID);
void __wrap_Trainer_Encounter(FieldBattleDTO*d,const SaveData*s,enum HeapID h){__real_Trainer_Encounter(d,s,h);}
#include "cutscenes/trade_sequence/main.h"
#include "overlay006/struct_npc_trade_animation_template.h"
#include "field_transition.h"
#include "save_player.h"
#include "party.h"
FS_EXTERN_OVERLAY(trade_sequence);
static BOOL play(FieldTask *task){
 static const ApplicationManagerTemplate app={TradeSequence_Init,TradeSequence_Main,TradeSequence_Exit,FS_OVERLAY_ID(trade_sequence)};
 static TradeAnimationTemplate a;
 SaveData *s=FieldSystem_GetSaveData(FieldTask_GetFieldSystem(task));
 Party *p=SaveData_GetParty(s);
 int *state=FieldTask_GetState(task);
 PSPNativeMemLog("trade task %d",*state);
 switch((*state)++){
 case 0:FieldTransition_FadeOut(task);break;
 case 1:FieldTransition_FinishMap(task);break;
 case 2:
 a.otherTrainer=SaveData_GetTrainerInfo(s);
 a.sendingPokemon=Pokemon_GetBoxPokemon(Party_GetPokemonBySlotIndex(p,0));
 a.receivingPokemon=Pokemon_GetBoxPokemon(Party_GetPokemonBySlotIndex(p,Party_GetCurrentCount(p)>1?1:0));
 a.options=SaveData_GetOptions(s);a.tradeType=TRADE_TYPE_NORMAL;a.background=TRADE_BACKGROUND_DAY;
 FieldTask_RunApplication(task,&app,&a);break;
 case 3:FieldTransition_StartMap(task);break;
 case 4:FieldTransition_FadeIn(task);break;
 default:return TRUE;
 }
 return FALSE;
}
BOOL __wrap_FieldTask_Run(FieldSystem *fs){
 static int n,host,joining,sync,ok;
 if(!FieldSystem_IsRunningTask(fs) && ++n>=80){
  if(n==80){
   FILE*f=fopen("host.txt","r");host=!!f;if(f)fclose(f);
   PSPNativeMemLog("[PAIR] start %d",host);
   if(host)CommManager_StartBattleServer(FieldSystem_GetSaveData(fs),0,0,NULL,0);
   else CommManager_StartBattleClient(FieldSystem_GetSaveData(fs),0,0,NULL,0);
  }
  if(CommSys_IsInitialized()){
   if(!(n%45))PSPNativeMemLog("[PAIR] n=%d wm=%d id=%d players=%d err=%d",n,WirelessManager_GetState(),CommSys_CurNetId(),CommSys_ConnectedCount(),CommSys_CheckError());
   if(!host && !joining && sub_02033808()>0){
    joining=1;PSPNativeMemLog("[PAIR] joining");CommManager_ConnectBattleClient(sub_0203383C(0));
   }
   if(!sync && CommSys_ConnectedCount()==2){
    sync=1;PSPNativeMemLog("[PAIR] two players");CommInfo_SendPlayerInfo();CommTiming_StartSync(71);
   }
   if(sync && host && sub_02032DC4(1))CommInfo_ServerSendArray();
   if(sync && n%60==0)PSPNativeMemLog("[PAIR] profiles=%d done=%d remote=%d",CommInfo_CountReceived(),CommInfo_IsDataFinishedReading(),sub_02032DC4(1-CommSys_CurNetId()));
   if(sync && !ok && CommInfo_IsDataFinishedReading() && CommTiming_IsSyncState(71)){ok=1;FieldSystem_CreateTask(fs,play,NULL);PSPNativeMemLog("[PAIR] SYNC OK");}
  }
 }
 return __real_FieldTask_Run(fs);
}
