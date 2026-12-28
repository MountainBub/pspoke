// Exercise exclusive creation, partial writes and cleanup without a Memory Stick.
#include <assert.h>
#include <string.h>
typedef int BOOL, SceIoStat;
enum { FALSE, TRUE, PSP_O_WRONLY = 1, PSP_O_CREAT = 2, PSP_O_EXCL = 4 };
static int statResult, opens, removes, closeError, failAfter, created;
static int denyCreate, zeroWrite, removeError, writing;
static unsigned written;
static unsigned CARD_GetBackupTotalSize(void) { return 512 * 1024; }
BOOL PSPNative_OpenBackup(const char *path) {
    assert(!strcmp(path, "test.sav") && !writing);
    return created && written == CARD_GetBackupTotalSize();
}
static int sceIoGetstat(const char *path, SceIoStat *st) {
    assert(path && st);
    return statResult;
}
static int sceIoOpen(const char *path, int flags, int mode) {
    assert(path && flags == (PSP_O_WRONLY | PSP_O_CREAT | PSP_O_EXCL) && mode == 0666);
    ++opens;
    if (created || denyCreate)
        return -1;
    writing = 1;
    created = 1;
    written = 0;
    return 7;
}
static int sceIoWrite(int fd, const unsigned char *bytes, unsigned n) {
    assert(writing && fd == 7 && n && n <= 8192);
    if (failAfter && written >= (unsigned)failAfter)
        return zeroWrite ? 0 : -1;
    if (n > 1234)
        n = 1234;
    for (unsigned i = 0; i < n; ++i)
        assert(bytes[i] == 0xff);
    written += n;
    return (int)n;
}
static int sceIoClose(int fd) {
    assert(writing && fd == 7);
    writing = 0;
    return closeError;
}
static int sceIoRemove(const char *path) {
    assert(!strcmp(path, "test.sav") && created && !writing);
    ++removes;
    if (removeError)
        return -1;
    created = 0;
    return 0;
}
#include "../../port/shared/save.h"

int main(void) {
    assert(!PSPokeOpenSave("test.sav") && !opens); // Existing invalid save.
    statResult = -1;
    assert(!PSPokeOpenSave("test.sav") && !opens);
    statResult = (int)0x80010002u;
    created = 1; // Another creator won the race after stat.
    assert(!PSPokeOpenSave("test.sav") && !removes && created);
    created = 0;
    failAfter = 1000;
    assert(!PSPokeOpenSave("test.sav") && removes == 1 && !created);
    failAfter = 0;
    closeError = -1;
    assert(!PSPokeOpenSave("test.sav") && removes == 2 && !created);
    closeError = 0;
    assert(PSPokeOpenSave("test.sav") && written == CARD_GetBackupTotalSize());
    assert(PSPokeOpenSave("test.sav") && opens == 4);

    // Missing file on unwritable storage. No descriptor or file to clean up.
    created = 0;
    denyCreate = 1;
    assert(!PSPokeOpenSave("test.sav") && opens == 5 && !created && removes == 2);
    denyCreate = 0;

    // Storage stalls mid-write and cleanup also fails. The next launch must
    // reject the leftover file without truncating it or treating it as new.
    failAfter = 1000;
    zeroWrite = removeError = 1;
    assert(!PSPokeOpenSave("test.sav") && !writing && created && removes == 3);
    unsigned partial = written;
    assert(partial > 0 && partial < CARD_GetBackupTotalSize());
    statResult = 0;
    assert(!PSPokeOpenSave("test.sav") && written == partial && opens == 6 && removes == 3);

    // Simulate removal of the unusable file and retry on writable storage.
    created = zeroWrite = removeError = failAfter = 0;
    statResult = (int)0x80010002u;
    assert(PSPokeOpenSave("test.sav") && written == CARD_GetBackupTotalSize() && !writing);
}
