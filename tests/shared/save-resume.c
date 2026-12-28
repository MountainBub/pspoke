// Use real stdio and the production card API. Host pointers need uintptr_t.
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/stat.h>
typedef int BOOL, SceUID, CARDResult, CARDBackupType, CARDRequest, CARDRequestMode;
typedef uint8_t u8;
typedef uint16_t u16;
typedef uintptr_t u32;
typedef void (*MIDmaCallback)(void *);
enum { FALSE, TRUE, CARD_RESULT_SUCCESS, CARD_RESULT_NO_RESPONSE, CARD_RESULT_FAILURE,
       CARD_RESULT_INVALID_PARAM, CARD_RESULT_UNSUPPORTED, CARD_BACKUP_TYPE_FLASH_4MBITS,
       CARD_REQ_READ_BACKUP, CARD_REQ_WRITE_BACKUP, CARD_REQ_VERIFY_BACKUP,
       CARD_REQUEST_MODE_RECV, CARD_REQUEST_MODE_SEND, CARD_REQUEST_MODE_SEND_VERIFY };
#define sceKernelCreateSema(...) 1
#define sceKernelDeleteSema(id) ((void)(id))
#define sceKernelWaitSema(...) 0
#define sceKernelSignalSema(...) 0
#define sceKernelGetSystemTimeWide() 1
static int shortWrite, failFlush;
static unsigned failedFlushes;
static size_t writeData(const void *src, size_t size, size_t count, FILE *stream) {
    return fwrite(src, size, shortWrite && count ? count - 1 : count, stream);
}
static int flushData(FILE *stream) {
    if (failFlush) {
        ++failedFlushes;
        return EOF;
    }
    return fflush(stream);
}
#define fwrite writeData
#define fflush flushData
#include "../../port/probes/native-backup-probe/backup.c"
#undef fwrite
#undef fflush

// Existing saves must never reach the PSP file creation or cleanup paths.
typedef struct stat SceIoStat;
#define sceIoGetstat stat
#define sceIoOpen(...) (abort(), -1)
#define sceIoWrite(fd, bytes, count) ((void)(bytes), (void)(count), abort(), -1)
#define sceIoClose(...) (abort(), -1)
#define sceIoRemove(...) abort()
#include "../../port/shared/save.h"

static void testExistingSaveSize(size_t size) {
    static u8 expected[BACKUP_BYTES + 1];
    assert(size <= sizeof expected);
    for (size_t i = 0; i < size; ++i)
        expected[i] = (u8)(i * 37 + i / 256 + 13);

    FILE *fixture = fopen("test.sav", "wb");
    assert(fixture && fwrite(expected, 1, size, fixture) == size);
    assert(fclose(fixture) == 0);
    if (size == BACKUP_BYTES) {
        assert(PSPokeOpenSave("test.sav"));
        assert(PSPNative_CloseBackup());
    } else {
        assert(!PSPokeOpenSave("test.sav"));
        assert(!file && mutex < 0);
    }

    fixture = fopen("test.sav", "rb");
    assert(fixture);
    for (size_t i = 0; i < size; ++i)
        assert(fgetc(fixture) == expected[i]);
    assert(fgetc(fixture) == EOF && feof(fixture) && !ferror(fixture));
    assert(fclose(fixture) == 0);
}

static unsigned generation, callbacks;
int PSPNativeResumedSince(unsigned *seen) {
    if (*seen == generation)
        return 0;
    *seen = generation;
    return 1;
}
static void createSave(long bytes) {
    FILE *f = fopen("test.sav", "wb");
    assert(f && fseek(f, bytes - 1, SEEK_SET) == 0);
    assert(fputc(0, f) == 0 && fclose(f) == 0);
}
static void completed(void *arg) { ++*(unsigned *)arg; }
static int writeByte(void) {
    u8 byte = 42;
    return CARDi_RequestStreamCommand((uintptr_t)&byte, 0, 1, completed, &callbacks, TRUE,
                                      CARD_REQ_WRITE_BACKUP, 0, CARD_REQUEST_MODE_SEND_VERIFY);
}

static int readByte(u8 *byte) {
    return CARDi_RequestStreamCommand(0, (uintptr_t)byte, 1, completed, &callbacks, TRUE,
                                      CARD_REQ_READ_BACKUP, 0, CARD_REQUEST_MODE_RECV);
}

static void testUnavailableStorage(void) {
    createSave(BACKUP_BYTES);
    assert(PSPNative_OpenBackup("test.sav"));
    CARD_LockBackup(1);
    // The open descriptor still works, but the path cannot be reopened.
    assert(rename("test.sav", "offline.sav") == 0);
    ++generation;
    u8 byte = 0xa5;
    assert(!readByte(&byte) && byte == 0xa5 && callbacks == 1);
    assert(CARD_GetResultCode() == CARD_RESULT_NO_RESPONSE && !CARD_WaitBackupAsync());
    assert(!writeByte() && callbacks == 2);
    assert(CARD_GetResultCode() == CARD_RESULT_NO_RESPONSE && !CARD_WaitBackupAsync());
    assert(!file && seenResume != generation);
    CARD_UnlockBackup(1);

    // Restore the same medium without another resume event or explicit open.
    assert(rename("offline.sav", "test.sav") == 0);
    CARD_LockBackup(1);
    assert(readByte(&byte) && byte == 0 && callbacks == 3);
    assert(CARD_GetResultCode() == CARD_RESULT_SUCCESS && seenResume == generation);
    assert(writeByte() && CARD_WaitBackupAsync() && callbacks == 4);
    assert(readByte(&byte) && byte == 42 && callbacks == 5);
    CARD_UnlockBackup(1);
    assert(PSPNative_CloseBackup());
    callbacks = 0;
}

static void testTruncatedReplacement(void) {
    createSave(BACKUP_BYTES);
    assert(PSPNative_OpenBackup("test.sav"));
    CARD_LockBackup(1);
    assert(rename("test.sav", "original.sav") == 0);
    createSave(BACKUP_BYTES - 1);
    ++generation;

    // Even an in-range write must fail if the whole save is one byte short.
    assert(!writeByte() && callbacks == 1);
    assert(CARD_GetResultCode() == CARD_RESULT_NO_RESPONSE && !CARD_WaitBackupAsync());
    u8 byte = 0xa5;
    assert(!readByte(&byte) && byte == 0xa5 && callbacks == 2);
    assert(CARD_GetResultCode() == CARD_RESULT_NO_RESPONSE);
    assert(!file && seenResume != generation);
    CARD_UnlockBackup(1);

    FILE *truncated = fopen("test.sav", "rb");
    assert(truncated);
    for (size_t i = 0; i < BACKUP_BYTES - 1; ++i)
        assert(fgetc(truncated) == 0);
    assert(fgetc(truncated) == EOF && feof(truncated) && !ferror(truncated));
    assert(fclose(truncated) == 0);

    // Retry the failed write directly, without another resume or explicit open.
    createSave(BACKUP_BYTES);
    CARD_LockBackup(1);
    assert(writeByte() && callbacks == 3 && CARD_WaitBackupAsync());
    assert(seenResume == generation && CARD_GetResultCode() == CARD_RESULT_SUCCESS);
    assert(readByte(&byte) && byte == 42 && callbacks == 4);
    CARD_UnlockBackup(1);
    assert(PSPNative_CloseBackup());
    FILE *original = fopen("original.sav", "rb");
    assert(original && fgetc(original) == 0 && fclose(original) == 0);
    FILE *replacement = fopen("test.sav", "rb");
    assert(replacement && fgetc(replacement) == 42 && fclose(replacement) == 0);
    callbacks = 0;
}

static void testShortWrite(CARDRequestMode mode) {
    const u8 payload[] = {11, 22, 33, 44};
    const unsigned offset = 254;
    unsigned completions = 0;
    createSave(BACKUP_BYTES);

    // Inspect the failed write after close, before retrying the same range.
    for (unsigned attempt = 0; attempt < 2; ++attempt) {
        assert(PSPokeOpenSave("test.sav"));
        CARD_LockBackup(1);
        shortWrite = attempt == 0;
        BOOL ok = CARDi_RequestStreamCommand((uintptr_t)payload, offset, sizeof payload, completed,
                                            &completions, TRUE, CARD_REQ_WRITE_BACKUP, 0, mode);
        shortWrite = 0;
        assert(completions == attempt + 1);
        assert(ok == (attempt == 1) && CARD_WaitBackupAsync() == ok);
        assert(CARD_GetResultCode() == (attempt ? CARD_RESULT_SUCCESS : CARD_RESULT_FAILURE));
        CARD_UnlockBackup(1);
        assert(PSPNative_CloseBackup());

        // A failed write can persist its prefix. The driver does not roll it back.
        size_t writtenBytes = attempt ? sizeof payload : sizeof payload - 1;
        FILE *saved = fopen("test.sav", "rb");
        assert(saved);
        for (size_t i = 0; i < BACKUP_BYTES; ++i) {
            int expected = i >= offset && i < offset + writtenBytes ? payload[i - offset] : 0;
            assert(fgetc(saved) == expected);
        }
        assert(fgetc(saved) == EOF && feof(saved) && !ferror(saved));
        assert(fclose(saved) == 0);
    }
}

static void flushCompleted(void *arg) {
    unsigned *calls = arg;
    assert(CARD_TryWaitBackupAsync()); // Completion alone does not imply success.
    assert(CARD_GetResultCode() == (failFlush ? CARD_RESULT_FAILURE : CARD_RESULT_SUCCESS));
    assert(CARD_WaitBackupAsync() == !failFlush);
    ++*calls;
}

static void testFlushFailure(CARDRequestMode mode) {
    unsigned calls = 0;
    const unsigned before = failedFlushes;
    u8 byte = 42;
    createSave(BACKUP_BYTES);
    assert(PSPokeOpenSave("test.sav"));
    CARD_LockBackup(1);
    failFlush = 1;
    assert(!CARDi_RequestStreamCommand((uintptr_t)&byte, 0, 1, flushCompleted, &calls, TRUE,
                                       CARD_REQ_WRITE_BACKUP, 0, mode));
    assert(failedFlushes == before + 1 && calls == 1);
    assert(CARD_GetResultCode() == CARD_RESULT_FAILURE && !CARD_WaitBackupAsync());

    // A later flush can still commit buffered bytes. Use a distinct retry value.
    failFlush = 0;
    byte = 73;
    assert(CARDi_RequestStreamCommand((uintptr_t)&byte, 0, 1, flushCompleted, &calls, TRUE,
                                      CARD_REQ_WRITE_BACKUP, 0, mode));
    assert(calls == 2 && CARD_GetResultCode() == CARD_RESULT_SUCCESS && CARD_WaitBackupAsync());
    CARD_UnlockBackup(1);
    assert(PSPNative_CloseBackup());
    FILE *saved = fopen("test.sav", "rb");
    assert(saved && fgetc(saved) == byte && fclose(saved) == 0);
}

int main(void) {
    testFlushFailure(CARD_REQUEST_MODE_SEND);
    testFlushFailure(CARD_REQUEST_MODE_SEND_VERIFY);
    testShortWrite(CARD_REQUEST_MODE_SEND);
    testShortWrite(CARD_REQUEST_MODE_SEND_VERIFY);
    testExistingSaveSize(BACKUP_BYTES - 1);
    testExistingSaveSize(BACKUP_BYTES + 1);
    testExistingSaveSize(BACKUP_BYTES);
    testUnavailableStorage();
    testTruncatedReplacement();
    createSave(8);
    assert(!PSPNative_OpenBackup("test.sav"));
    createSave(BACKUP_BYTES);
    assert(PSPNative_OpenBackup("test.sav"));
    CARD_LockBackup(1);
    assert(rename("test.sav", "old.sav") == 0);
    ++generation;
    assert(!writeByte() && CARD_GetResultCode() == CARD_RESULT_NO_RESPONSE);
    assert(!file && seenResume != generation);
    assert(!CARD_IdentifyBackup(CARD_BACKUP_TYPE_FLASH_4MBITS));
    createSave(8);
    assert(!writeByte() && !CARD_WaitBackupAsync());
    assert(!file && seenResume != generation);
    createSave(BACKUP_BYTES + 1);
    assert(!writeByte() && !file && seenResume != generation);
    createSave(BACKUP_BYTES);
    assert(CARD_IdentifyBackup(CARD_BACKUP_TYPE_FLASH_4MBITS));
    assert(writeByte() && CARD_WaitBackupAsync() && callbacks == 4);
    assert(file && seenResume == generation);
    shortWrite = 1;
    assert(!writeByte() && CARD_GetResultCode() == CARD_RESULT_FAILURE);
    shortWrite = 0;
    failFlush = 1;
    assert(!writeByte() && CARD_GetResultCode() == CARD_RESULT_FAILURE);
    failFlush = 0;
    assert(writeByte() && callbacks == 7);
    CARD_UnlockBackup(1);
    assert(PSPNative_CloseBackup());
    FILE *old = fopen("old.sav", "rb"), *fresh = fopen("test.sav", "rb");
    assert(old && fresh && fgetc(old) == 0 && fgetc(fresh) == 42);
    fclose(old);
    fclose(fresh);

    // A failed reopen still owns the session lock until explicit shutdown.
    assert(PSPNative_OpenBackup("test.sav"));
    CARD_LockBackup(1);
    ++generation;
    assert(remove("test.sav") == 0);
    assert(!CARD_IdentifyBackup(CARD_BACKUP_TYPE_FLASH_4MBITS) && !file);
    CARD_UnlockBackup(1);
    assert(!PSPNative_OpenBackup("old.sav"));
    assert(PSPNative_CloseBackup());
    assert(PSPNative_OpenBackup("old.sav"));
    assert(PSPNative_CloseBackup());
}
