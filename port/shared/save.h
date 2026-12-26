#pragma once
#include <pspiofilemgr.h>
#include <string.h>
extern BOOL PSPNative_OpenBackup(const char *path);
static BOOL PSPokeOpenSave(const char *path) {
    if (PSPNative_OpenBackup(path))
        return TRUE;

    /* Only a missing file means a fresh cartridge. Preserve even malformed saves. */
    SceIoStat st;
    if ((unsigned)sceIoGetstat(path, &st) != 0x80010002u)
        return FALSE; /* PSP ENOENT */
    int fd = sceIoOpen(path, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_EXCL, 0666);
    if (fd < 0)
        return FALSE;
    unsigned char erased[8192];
    memset(erased, 0xff, sizeof erased);
    unsigned remaining = CARD_GetBackupTotalSize();
    while (remaining) {
        unsigned count = remaining < sizeof erased ? remaining : sizeof erased;
        int written = sceIoWrite(fd, erased, count);
        if (written <= 0)
            break;
        remaining -= written;
    }
    if (sceIoClose(fd) < 0 || remaining) {
        sceIoRemove(path);
        return FALSE;
    }
    return PSPNative_OpenBackup(path);
}
