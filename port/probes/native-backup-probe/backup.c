#include <nitro.h>
#include <pspkernel.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define BACKUP_BYTES (512u*1024u)
static FILE *file;static char backupPath[256];
static SceUID mutex=-1;
static int owner=-1;
static CARDResult result=CARD_RESULT_NO_RESPONSE;
static unsigned long long lastWriteUs; /* system time of the last backup write, 0 = none yet */
extern int PSPNativeResumedSince(unsigned *);
static unsigned seenResume;

static FILE *OpenValidatedBackup(const char *path) {
    FILE *candidate = fopen(path, "r+b");
    if (candidate && (fseek(candidate, 0, SEEK_END) || ftell(candidate) != BACKUP_BYTES)) {
        fclose(candidate);
        return NULL;
    }
    return candidate;
}

BOOL PSPNative_OpenBackup(const char *path) {
    if (mutex >= 0 || owner != -1 || !path || strlen(path) >= sizeof backupPath)
        return FALSE;
    unsigned generation = seenResume;
    PSPNativeResumedSince(&generation);
    FILE *candidate = OpenValidatedBackup(path);
    if (!candidate)
        return FALSE;
    mutex = sceKernelCreateSema("NativeBackup", 0, 1, 1, NULL);
    if (mutex < 0) {
        fclose(candidate);
        return FALSE;
    }
    strcpy(backupPath, path);
    file = candidate;
    seenResume = generation;
    result = CARD_RESULT_SUCCESS;
    return TRUE;
}

/* The lock protects the stream. Commit the generation only after a successful
 * reopen so a transient Memory Stick failure can be retried on the next request. */
static BOOL BackupReady(void) {
    if (mutex < 0 || owner < 0)
        return FALSE;
    unsigned generation = seenResume;
    if (!PSPNativeResumedSince(&generation) && file)
        return TRUE;
    // The semaphore owns the session even while storage is unavailable.
    if (file) {
        FILE *stale = file;
        file = NULL;
        fclose(stale);
    }
    FILE *fresh = OpenValidatedBackup(backupPath);
    if (!fresh)
        return FALSE;
    file = fresh;
    seenResume = generation;
    return TRUE;
}
BOOL PSPNative_CloseBackup(void) {
    if (owner != -1 || mutex < 0)
        return FALSE;
    int status = file ? fclose(file) : 0;
    file = NULL;
    sceKernelDeleteSema(mutex);
    mutex = -1;
    result = status ? CARD_RESULT_FAILURE : CARD_RESULT_SUCCESS;
    return status == 0;
}
void CARD_LockBackup(u16 id){if(mutex<0||sceKernelWaitSema(mutex,1,NULL)<0)abort();owner=id;}
void CARD_UnlockBackup(u16 id){if(owner!=id)abort();owner=-1;if(sceKernelSignalSema(mutex,1)<0)abort();}
BOOL CARD_IdentifyBackup(CARDBackupType type) {
    unsigned generation = seenResume;
    if (type != CARD_BACKUP_TYPE_FLASH_4MBITS)
        result = CARD_RESULT_UNSUPPORTED;
    else if (owner >= 0 ? BackupReady() : (file && !PSPNativeResumedSince(&generation)))
        result = CARD_RESULT_SUCCESS;
    else
        result = CARD_RESULT_NO_RESPONSE;
    return result == CARD_RESULT_SUCCESS;
}
u32 CARD_GetBackupTotalSize(void){return BACKUP_BYTES;}
u32 CARD_GetBackupSectorSize(void){return 65536;}
u32 CARD_GetBackupPageSize(void){return 256;}
CARDResult CARD_GetResultCode(void){return result;}
BOOL CARD_TryWaitBackupAsync(void){return TRUE;}
BOOL CARD_WaitBackupAsync(void){return result==CARD_RESULT_SUCCESS;}
void CARD_CancelBackupAsync(void){} /* Synchronous work has already completed. */
static BOOL Verify(u32 offset,const u8 *source,u32 length){
 u8 buf[256];if(fseek(file,offset,SEEK_SET))return FALSE;
 while(length){u32 amount=length>sizeof(buf)?sizeof(buf):length;if(fread(buf,1,amount,file)!=amount||memcmp(buf,source,amount))return FALSE;source+=amount;length-=amount;}
 return TRUE;
}
BOOL CARDi_RequestStreamCommand(u32 src,u32 dst,u32 length,MIDmaCallback callback,void *arg,BOOL async,CARDRequest request,int retry,CARDRequestMode mode){
 (void)async;(void)retry;
 u32 offset=request==CARD_REQ_READ_BACKUP?src:dst;
 result=CARD_RESULT_SUCCESS;
 if(!BackupReady())result=CARD_RESULT_NO_RESPONSE;
 else if(offset>BACKUP_BYTES||length>BACKUP_BYTES-offset)result=CARD_RESULT_INVALID_PARAM;
 else if(request==CARD_REQ_READ_BACKUP){
  if(mode!=CARD_REQUEST_MODE_RECV||(!dst&&length))result=CARD_RESULT_INVALID_PARAM;
  else if(fseek(file,offset,SEEK_SET)||fread((void*)(uintptr_t)dst,1,length,file)!=length)result=CARD_RESULT_FAILURE;
 }else if(request==CARD_REQ_WRITE_BACKUP){
  if((mode!=CARD_REQUEST_MODE_SEND&&mode!=CARD_REQUEST_MODE_SEND_VERIFY)||(!src&&length))result=CARD_RESULT_INVALID_PARAM;
  else if(fseek(file,offset,SEEK_SET)||fwrite((const void*)(uintptr_t)src,1,length,file)!=length||fflush(file))result=CARD_RESULT_FAILURE;
  else if(mode==CARD_REQUEST_MODE_SEND_VERIFY&&!Verify(offset,(const u8*)(uintptr_t)src,length))result=CARD_RESULT_FAILURE;
  lastWriteUs=sceKernelGetSystemTimeWide();
 }else if(request==CARD_REQ_VERIFY_BACKUP){
  if(mode!=CARD_REQUEST_MODE_SEND||(!src&&length))result=CARD_RESULT_INVALID_PARAM;
  else if(!Verify(offset,(const u8*)(uintptr_t)src,length))result=CARD_RESULT_FAILURE;
 }else result=CARD_RESULT_UNSUPPORTED;
 BOOL ok=result==CARD_RESULT_SUCCESS;if(callback)callback(arg);return ok;
}
/* L+R+SELECT quit (frame.c): a game save is several writes spread over many frames, under CARD_LockBackup. Only
   report idle when no one holds the backup and nothing was written for `us` microseconds, so quitting never cuts a
   save in half. Every write is already flushed, so there is nothing left to write out. */
int PSPNativeBackupIdleFor(unsigned long long us){
 return owner==-1&&(!lastWriteUs||sceKernelGetSystemTimeWide()-lastWriteUs>=us);
}
