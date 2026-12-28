/* TEST/DIAGNOSTIC instrumentation for the native Platinum port.
 *
 * Purpose: establish, with numbers rather than guesses, how much malloc heap the
 * renderer and the C library actually hold at each scene transition, and in
 * particular at the player name-entry keyboard, which is where a physical
 * PSP-3001 was reported to black-screen and power off.
 *
 * Everything here is event driven (scene transitions and new allocation high
 * water marks), never per frame: sceKernelGetSystemTimeLow and printf are
 * expensive under PPSSPP and would swamp the measurement.
 *
 * PSP_NATIVE_MEMLOG=1 also mirrors every line into a plain text file next to
 * the EBOOT on the memory stick, because printf goes nowhere on real hardware.
 */
#include "../shared/memlog.h"
#include <pspkernel.h>
#include <pspsysmem.h>
#include <malloc.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#ifndef PSP_NATIVE_MEMLOG
#define PSP_NATIVE_MEMLOG 0
#endif

/* Renderer-side accounting (defined in ../native-osk-render). */
/* Weak so the same probe can also be linked against the unmodified
 * native-next-render library for before/after comparison. */
extern void PSPNativeRenderMemStats(unsigned *count, unsigned *bytes, unsigned *high, unsigned *calls,
                                    unsigned *fails, unsigned *guHigh, unsigned *guCap) __attribute__((weak));
extern void PSPNativeG3CacheStats(unsigned *entries, unsigned *bytes, unsigned *highBytes,
                                  unsigned *highEntries, unsigned *retries, unsigned *oversize,
                                  unsigned *evictions) __attribute__((weak));
extern unsigned PSPNativeRenderFrameCount(void);

#if PSP_NATIVE_MEMLOG
/* Relative path: a PSP game's working directory is the folder holding the EBOOT. */
static const char *const kLogPath = "native-memlog.txt";
static int logStarted;

static void WriteLog(const char *data, unsigned size) {
    SceUID fd = sceIoOpen(kLogPath, logStarted ? (PSP_O_WRONLY | PSP_O_APPEND)
                                               : (PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC), 0777);
    if (fd < 0)
        return;
    logStarted = 1;
    while (size) {
        int n = sceIoWrite(fd, data, size);
        if (n <= 0)
            break;
        data += n;
        size -= n;
    }
    sceIoClose(fd);
}
#if defined(PSP_NATIVE_DEV) && defined(PSPOKE_FULLDEX)
// Group the main thread's periodic report into one card transaction.
static char report[4096];
static unsigned used;
static int reporting;
void PSPNativeReportBatch(int begin) {
    reporting = begin ? sceKernelGetThreadId() : 0;
    if (!begin && used) {
        WriteLog(report, used);
        used = 0;
    }
}
#endif
#endif

void PSPNativeMemLog(const char *fmt, ...) {
#ifdef PSP_NATIVE_DEV
    // Keep the texture, list-cache and heap counters at the end of [PERF].
    char line[768];
#else
    char line[400];
#endif
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    printf("%s\n", line);
#if PSP_NATIVE_MEMLOG
    unsigned n = strlen(line);
    line[n++] = '\n';
#if defined(PSP_NATIVE_DEV) && defined(PSPOKE_FULLDEX)
    if (reporting && reporting == sceKernelGetThreadId()) {
        if (used + n > sizeof report || !strncmp(line, "[FATAL]", 7)) {
            WriteLog(report, used);
            used = 0;
        }
        if (strncmp(line, "[FATAL]", 7)) {
            memcpy(report + used, line, n);
            used += n;
            return;
        }
    }
#endif
    WriteLog(line, n);
#endif
}

/* uordblks is the honest "bytes currently handed out by malloc": it covers the
 * renderer atlases, the renderer texture cache, the overlay data snapshots and
 * anything newlib itself allocated. arena is how far the heap has grown. */
extern unsigned PSPNativeStackHighWater(unsigned *);
extern void PSPNativeRomFSStats(unsigned *, unsigned *, unsigned *, unsigned *) __attribute__((weak));
void PSPNativeMemReport(const char *tag) {
    struct mallinfo mi = mallinfo();
    unsigned aCount = 0, aBytes = 0, aHigh = 0, aCalls = 0, aFails = 0, guHigh = 0, guCap = 0;
    unsigned tEnt = 0, tBytes = 0, tHighB = 0, tHighE = 0, tRetry = 0, tOver = 0, tEvict = 0;
    if (PSPNativeRenderMemStats) {
        PSPNativeRenderMemStats(&aCount, &aBytes, &aHigh, &aCalls, &aFails, &guHigh, &guCap);
    }
    if (PSPNativeG3CacheStats) {
        PSPNativeG3CacheStats(&tEnt, &tBytes, &tHighB, &tHighE, &tRetry, &tOver, &tEvict);
    }
    unsigned stackTotal = 0, stackUsed = PSPNativeStackHighWater(&stackTotal);
    unsigned fsOpen = 0, fsHigh = 0, fsOpenFail = 0, fsReadFail = 0;
    if (PSPNativeRomFSStats) {
        PSPNativeRomFSStats(&fsOpen, &fsHigh, &fsOpenFail, &fsReadFail);
    }
    PSPNativeMemLog("[MEM] %s frame=%u stack=%u/%u heap_used=%d heap_free=%d heap_arena=%d "
                    "part_maxfree=%d part_totalfree=%d "
                    "atlas=%u/%u B (high %u B, calls %u, fails %u) "
                    "tex=%u ent/%u B (high %u B/%u ent, retries %u, oversize %u, evict %u) "
                    "gulist_high=%u/%u rom_open=%u/%u (open_fail %u, read_fail %u)",
                    tag, PSPNativeRenderFrameCount(), stackUsed, stackTotal, mi.uordblks, mi.fordblks,
                    mi.arena, (int)sceKernelMaxFreeMemSize(), (int)sceKernelTotalFreeMemSize(), aCount,
                    aBytes, aHigh, aCalls, aFails, tEnt, tBytes, tHighB, tHighE, tRetry, tOver, tEvict,
                    guHigh, guCap, fsOpen, fsHigh, fsOpenFail, fsReadFail);
}

/* ------------------------------------------------------------------ scenes */
/* Every scene in this game is entered through ApplicationManager_New with a
 * known const template, so wrapping it gives exact, cheap scene markers. */
#define T(name) extern const char name[];
T(gTitleScreenAppTemplate)
T(gMainMenuAppTemplate) T(gOpeningCutsceneAppTemplate) T(gGameStartNewSaveAppTemplate)
    T(gGameStartLoadSaveAppTemplate) T(gGameStartRowanIntroAppTemplate) T(gRowanIntroAppTemplate)
        T(gNamingScreenAppTemplate) T(gPokemonPartyAppTemplate) T(gFieldMapTemplate)
            T(gFieldSystemNewGameTemplate)
#undef T

                static const char *TemplateName(const void *t) {
#define M(name)                                                                                              \
    if ((const char *)t == name)                                                                             \
        return #name;
    M(gTitleScreenAppTemplate)
    M(gMainMenuAppTemplate) M(gOpeningCutsceneAppTemplate) M(gGameStartNewSaveAppTemplate)
        M(gGameStartLoadSaveAppTemplate) M(gGameStartRowanIntroAppTemplate) M(gRowanIntroAppTemplate)
            M(gNamingScreenAppTemplate) M(gPokemonPartyAppTemplate) M(gFieldMapTemplate)
                M(gFieldSystemNewGameTemplate)
#undef M
                    return NULL;
}

extern void *__real_ApplicationManager_New(const void *tmpl, void *args, int heapID);

/* naming_osk.c: hands back the substitute naming application. */
extern const void *PSPNativeNamingOskTemplate(int heapID);

void *__wrap_ApplicationManager_New(const void *tmpl, void *args, int heapID) {
#ifdef PSPOKE_FULLDEX
    extern void FullDexBootPair(int);
    FullDexBootPair(tmpl == gOpeningCutsceneAppTemplate || tmpl == gTitleScreenAppTemplate);
    extern void FullDexFieldResources(int);
    FullDexFieldResources((const char *)tmpl == gFieldMapTemplate);
#endif
    const char *name = TemplateName(tmpl);
#if !defined(PSPOKE_FULLDEX) || defined(PSP_NATIVE_DEV)
    char tag[64];
    if (name) {
        snprintf(tag, sizeof(tag), "enter %s", name);
    } else {
        snprintf(tag, sizeof(tag), "enter app@%p", tmpl);
    }
    PSPNativeMemReport(tag);

#endif
    // FullDex uses Platinum's character tables and per-field limits.
    // Retain the firmware dialog as an opt-in hardware fallback.
#ifndef PSP_NATIVE_KEEP_DS_NAMING
    if ((const char *)tmpl == gNamingScreenAppTemplate) {
#ifdef PSPOKE_FULLDEX
        extern int FullDexFirmwareKeyboard(void);
        if (FullDexFirmwareKeyboard())
#endif
        {
            const void *sub = PSPNativeNamingOskTemplate(heapID);
            PSPNativeMemLog("[OSK] using PSP keyboard");
            return __real_ApplicationManager_New(sub, args, heapID);
        }
    }
#endif

    {
        void *r = __real_ApplicationManager_New(tmpl, args, heapID);
        if (name && (const char *)tmpl == gNamingScreenAppTemplate) {
            PSPNativeMemReport("NAME-ENTRY constructed");
        }
        return r;
    }
}

/* New-high-water tracking: reported only when malloc usage climbs past the next
 * 128 KiB step, so it is an event log, not a per-frame log. */
void PSPNativeMemPoll(void) {
#if !defined(PSPOKE_FULLDEX) || defined(PSP_NATIVE_DEV)
    static int step;
    struct mallinfo mi = mallinfo();
    int next = mi.uordblks / (128 * 1024);
    if (next > step) {
        step = next;
        PSPNativeMemReport("heap high water");
    }
#endif
}

/* --------------------------------------------------------------- fatalities
 * Every fatal path in the port used to be printf + abort(). On a real PSP that
 * is a black screen and a power-off with no evidence at all. Route them through
 * the card log first, and record the last scene and the memory picture with
 * them, so the user can read native-memlog.txt off the memory stick afterwards. */
void PSPNativeFatal(const char *what) {
#ifdef PSPOKE_FULLDEX
    extern void PSPPersistFatal(const char *);
    PSPPersistFatal(what);
#endif
    PSPNativeMemLog("[FATAL] %s", what);
    PSPNativeMemReport("at fatal");
    abort();
}

#ifdef PSPOKE_FULLDEX
/* Keep the last cutscene trace even when a console powers off. Never log
 * trainer data or write to the save. */
void PSPTradeTrace(int phase) {
    static const char *const steps[] = {"send",   "tube",    "flyby",     "wormhole", "receive ball",
                                        "reveal", "receive", "finishing", "complete"};
    FILE *log = fopen("trade.log", phase < 0 ? "w" : "a");
    if (!log)
        return;
    const char *name = phase == -2                                      ? "animation skipped"
                       : (unsigned)phase < sizeof steps / sizeof *steps ? steps[phase]
                                                                        : "init";
    fprintf(log, "%u ms  %s\n", (unsigned)(sceKernelGetSystemTimeWide() / 1000), name);
    fclose(log);
}

#include "../shared/config.h"
int PSPTradeSkipAnimation(void) {
    int skip = !PSPokeLoadConfig(0).tradeAnimation;
    if (skip)
        PSPTradeTrace(-2);
    return skip;
}
#endif

#ifdef PSPOKE_FULLDEX
// Independent of the per-boot memlog. Batch setup events by phase to
// reduce Memory Stick latency. Never log entered text or save contents.
static const char *volatile keyboardStage;
static void persistDiagnostic(const char *path, const char *line) {
    SceUID fd = sceIoOpen(path, PSP_O_CREAT | PSP_O_APPEND | PSP_O_WRONLY, 0777);
    if (fd < 0)
        return;
    sceIoWrite(fd, line, strlen(line));
    sceIoClose(fd);
}

void PSPKeyboardTrace(const char *stage) {
    static char batch[1024];
    static unsigned used;
    char line[144];
    keyboardStage = stage;
    snprintf(line, sizeof line, "[KEYBOARD] frame=%u %s\n", PSPNativeRenderFrameCount(), stage);
    unsigned len = strlen(line);
    if (used + len >= sizeof batch) {
        persistDiagnostic("keyboard-trace.txt", batch);
        used = 0;
    }
    memcpy(batch + used, line, len + 1);
    used += len;
    if (!strcmp(stage, "create heap") || !strcmp(stage, "first software draw complete") ||
        !strcmp(stage, "hardware rendering") || !strcmp(stage, "software rendering") ||
        !strcmp(stage, "ready for input") || !strcmp(stage, "closed")) {
        persistDiagnostic("keyboard-trace.txt", batch);
        used = 0;
    }
    if (!strcmp(stage, "closed"))
        keyboardStage = NULL;
}

void PSPPersistFatal(const char *what) {
    char line[320];
    snprintf(line, sizeof line, "[FATAL] %s\n", what);
    persistDiagnostic("native-crash.txt", line);
}

// GCC passes the source location first in both UBSan descriptor types.
typedef struct {
    const char *file;
    unsigned line, column;
} CheckLocation;
extern void __real_abort(void) __attribute__((noreturn));
static void recordFault(const char *reason, const CheckLocation *loc, unsigned value, void *caller)
    __attribute__((noreturn));
static void recordFault(const char *reason, const CheckLocation *loc, unsigned value, void *caller) {
    char line[384];
    const char *stage = keyboardStage;
    const char *file = loc ? strrchr(loc->file, '/') : NULL;
    // Relative to a known symbol in the matching ELF, independent of PRX relocation.
    snprintf(line, sizeof line, "[FAULT] %s %s:%u:%u value=%08x caller=%p anchor=%p frame=%u keyboard=%s\n",
             reason, loc ? (file ? file + 1 : loc->file) : "-", loc ? loc->line : 0, loc ? loc->column : 0,
             value, caller, (void *)PSPKeyboardTrace, PSPNativeRenderFrameCount(),
             stage ? stage : "inactive");
    persistDiagnostic("native-crash.txt", line);
    PSPNativeMemLog("%s", line);
    __real_abort();
}

void __wrap_abort(void) {
    recordFault("abort", NULL, 0, __builtin_return_address(0));
}
void __ubsan_handle_out_of_bounds_abort(void *data, void *index) {
    recordFault("array bounds", data, (unsigned)index, __builtin_return_address(0));
}
void __ubsan_handle_type_mismatch_v1_abort(void *data, void *ptr) {
    recordFault(ptr ? "misaligned access" : "null access", data, (unsigned)ptr, __builtin_return_address(0));
}
#endif
