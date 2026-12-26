#pragma once
#include <errno.h>
#include <string.h>
#include <stdio.h>
#include <pspkernel.h>
extern void PSPNativeMemLog(const char *, ...);

// Retry only failed cache fills. A partial block must never become a cache hit.
static int FillRomBlock(FILE **stream, FILE *(*openStream)(void), unsigned char *dst, unsigned base,
                        unsigned want, int seek, int reopen) {
    for (unsigned attempt = 0; attempt < 3; attempt++) {
        const char *stage = "open";
        size_t got = 0;
        if (attempt)
            sceKernelDelayThread(attempt * 50000);
        if (reopen || attempt) {
            FILE *fresh = openStream();
            if (!fresh)
                goto failed;
            fclose((*stream));
            (*stream) = fresh;
            seek = 1;
        }
        clearerr((*stream));
        stage = "seek";
        if (seek && fseek((*stream), (long)base, SEEK_SET))
            goto failed;
        stage = "read";
        got = want ? fread(dst, 1, want, (*stream)) : 0;
        if (got == want && !ferror((*stream))) {
            if (attempt)
                PSPNativeMemLog("[ROMFS] recovered block=%u attempt=%u", base, attempt + 1);
            return 1;
        }
        if (!ferror((*stream)))
            stage = "short";
    failed:
        PSPNativeMemLog("[ROMFS] %s block=%u bytes=%u/%u errno=%d attempt=%u/3", stage, base, (unsigned)got,
                        want, got < want && !strcmp(stage, "short") ? 0 : errno, attempt + 1);
    }
    return 0;
}
