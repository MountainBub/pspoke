/* Card log for the SoulSilver native port (playbook item 2).
 * printf is invisible on a real PSP. Every line that matters for a post-mortem
 * is mirrored to native-memlog.txt next to the EBOOT. Developer builds
 * group the game thread's messages by frame. Fatal reports flush immediately. */
#include "../../shared/memlog.h"
#include <pspkernel.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#ifndef PSP_NATIVE_MEMLOG
#define PSP_NATIVE_MEMLOG 0
#endif
#if PSP_NATIVE_MEMLOG
static int started;
static void WriteLog(const char *data, unsigned size) {
    SceUID fd =
        sceIoOpen("native-memlog.txt",
                  started ? (PSP_O_WRONLY | PSP_O_APPEND) : (PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC), 0777);
    if (fd < 0)
        return;
    started = 1;
    while (size) {
        int n = sceIoWrite(fd, data, size);
        if (n <= 0)
            break;
        data += n;
        size -= n;
    }
    sceIoClose(fd);
}

#ifdef PSP_NATIVE_DEV
// Same bounded batching as Platinum's memprobe, scoped to a game frame.
static char frameLog[4096];
static unsigned used;
static SceUID owner;

static void FlushFrameLog(void) {
    if (used)
        WriteLog(frameLog, used);
    used = 0;
}

void PSPNativeReportBatch(int begin) {
    if (begin)
        owner = sceKernelGetThreadId();
    else {
        owner = 0;
        FlushFrameLog();
    }
}
#endif
#endif

void PSPNativeMemLog(const char *fmt, ...) {
#ifdef PSP_NATIVE_DEV
    char line[768];
#else
    char line[400];
#endif
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(line, sizeof line, fmt, ap);
    va_end(ap);
    printf("%s\n", line);
#if PSP_NATIVE_MEMLOG
    unsigned n = strlen(line);
    line[n++] = '\n';
#ifdef PSP_NATIVE_DEV
    if (owner && owner == sceKernelGetThreadId()) {
        const int fatal = !strncmp(line, "[FATAL]", 7);
        if (fatal || used + n > sizeof(frameLog))
            FlushFrameLog();
        if (!fatal) {
            memcpy(frameLog + used, line, n);
            used += n;
            return;
        }
    }
#endif
    WriteLog(line, n);
#endif
}

void PSPNativeFatal(const char *message) {
    PSPNativeMemLog("[FATAL] %s", message);
    sceKernelExitGame();
    for (;;)
        sceKernelSleepThread();
}
