#include <nitro.h>
#include <pspkernel.h>
#include <pspdisplay.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <stdarg.h>
extern void PSPNativeMemLog(const char *, ...);
extern void PSPNativeFatal(const char *);

#define arena s_HW_MAIN_MEM
#define ARENA_BYTES (6 * 1024 * 1024)
static uintptr_t lo, hi;
void OS_Init(void) {
    OS_InitThread();
    lo = (uintptr_t)arena;
    hi = lo + ARENA_BYTES;
    printf("[STARTUP] OS arena initialized 6MiB in main backing\n");
}
void *OS_AllocFromArenaLo(OSArenaId id, u32 size, u32 align) {
    if (id != OS_ARENA_MAIN || !align || (align & (align - 1)))
        abort();
    uintptr_t p = (lo + align - 1) & ~(align - 1);
    if (p + size > hi)
        return NULL;
    lo = p + size;
    return (void *)p;
}
void *OS_AllocFromArenaHi(OSArenaId id, u32 size, u32 align) {
    if (id != OS_ARENA_MAIN || !align || (align & (align - 1)))
        abort();
    uintptr_t p = (hi - size) & ~(align - 1);
    if (size > hi - lo || p < lo)
        return NULL;
    hi = p;
    return (void *)p;
}
#ifdef PSP_NATIVE_DETERMINISTIC_TICK
/* TEST ONLY: make the game's clock a pure function of the frame count so two builds of
   different speed take identical game paths (A/B exactness runs in PPSSPP). Never release. */
extern unsigned PSPNativeRenderFrameCount(void);
static uint64_t PSPNativeTestClockUs(void) {
    return (uint64_t)PSPNativeRenderFrameCount() * 33333ULL;
}
#define PSP_NATIVE_CLOCK_US() PSPNativeTestClockUs()
void OS_GetLowEntropyData(u32 *data) {
    for (int i = 0; i < 8; i++)
        data[i] = 0x12345678u ^ (i * 0x9e3779b9u);
}
#else
#define PSP_NATIVE_CLOCK_US() sceKernelGetSystemTimeWide()
void OS_GetLowEntropyData(u32 *data) {
    u64 t = sceKernelGetSystemTimeWide();
    for (int i = 0; i < 8; i++)
        data[i] = (u32)(t >> (i & 1 ? 32 : 0)) ^ (i * 0x9e3779b9u);
}
#endif

static uint64_t tickStartUs;
static OSTick tickBase;
static BOOL tickReady;
void OS_InitTick(void) {
    tickStartUs = PSP_NATIVE_CLOCK_US();
    tickBase = 0;
    tickReady = TRUE;
}
BOOL OS_IsTickAvailable(void) {
    return tickReady;
}
OSTick OS_GetTick(void) {
    uint64_t elapsed = PSP_NATIVE_CLOCK_US() - tickStartUs;
    // DS OS ticks use systemclock/64, not PSP microseconds. Split the quotient
    // to avoid multiplying a long-running microsecond count past64bits.
    return tickBase + (elapsed / 64000000u) * OS_SYSTEM_CLOCK +
           ((elapsed % 64000000u) * OS_SYSTEM_CLOCK) / 64000000u;
}
u16 OS_GetTickLo(void) {
    return (u16)OS_GetTick();
}
void OS_SetTick(OSTick value) {
    tickStartUs = PSP_NATIVE_CLOCK_US();
    tickBase = value;
    tickReady = TRUE;
}

static OSIntrMode intr;
OSIntrMode OS_DisableInterrupts(void) {
    OSIntrMode old = intr;
    intr = 1;
    return old;
}
OSIntrMode OS_RestoreInterrupts(OSIntrMode mode) {
    OSIntrMode old = intr;
    intr = mode;
    return old;
}
static OSProcMode procMode = OS_PROCMODE_SYS;
extern BOOL PSPNativeAlarmInCallback(void);
OSProcMode OS_GetProcMode(void) {
    return PSPNativeAlarmInCallback() ? OS_PROCMODE_IRQ : procMode;
}
static OSIrqFunction callbacks[32];
static OSIrqMask mask;
void OS_SetIrqFunction(OSIrqMask bits, OSIrqFunction fn) {
    for (int i = 0; i < 32; i++)
        if (bits & (1u << i))
            callbacks[i] = fn;
}
OSIrqMask OS_EnableIrqMask(OSIrqMask bits) {
    OSIrqMask old = mask;
    mask |= bits;
    return old;
}
void SIM_handleAssertionFailureMsg(const char *file, unsigned line, const char *fmt, ...) {
    char m[160];
    va_list a;
    va_start(a, fmt);
    vsnprintf(m, sizeof(m), fmt, a);
    va_end(a);
    char b[256];
    snprintf(b, sizeof(b), "SDK assertion %s:%u %s", file, line, m);
    PSPNativeFatal(b);
}
void ErrorHandling_AssertFail(void) {
    PSPNativeFatal("game assertion (ErrorHandling_AssertFail)");
}
void OS_Terminate(void) {
    PSPNativeFatal("OS_Terminate");
}

static u32 cardIcacheThreshold, cardDcacheThreshold;
void CARD_SetCacheFlushThreshold(u32 icache, u32 dcache) {
    cardIcacheThreshold = icache;
    cardDcacheThreshold = dcache;
    printf("[STARTUP] CARD cache thresholds %lu/%lu; synchronous stdio backend\n", (unsigned long)icache,
           (unsigned long)dcache);
}

void OS_WaitIrq(BOOL clear, OSIrqMask bits) {
    if (bits != OS_IE_V_BLANK) {
        char b[64];
        snprintf(b, sizeof(b), "unsupported IRQ wait %08lx", (unsigned long)bits);
        PSPNativeFatal(b);
    }
    if (clear)
        s_HW_INTR_CHECK_BUF &= ~bits;
    extern void PSPNativeVBlankWait(void);
    PSPNativeVBlankWait();
    extern void PSPNativeInputVBlank(void);
    PSPNativeInputVBlank();
    if (!intr && (mask & bits) && callbacks[0]) {
        OSProcMode old = procMode;
        procMode = OS_PROCMODE_IRQ;
        callbacks[0]();
        procMode = old;
    }
}

/* Native PSP cache maintenance: preserves the SDK visibility contract for GE. */
OSIrqMask OS_DisableIrqMask(OSIrqMask bits) {
    OSIrqMask old = mask;
    mask &= ~bits;
    return old;
}
OSIrqMask OS_SetIrqMask(OSIrqMask bits) {
    OSIrqMask old = mask;
    mask = bits;
    return old;
}
OSIrqMask OS_ResetRequestIrqMask(OSIrqMask bits) {
    OSIrqMask old = reg_OS_IF;
    reg_OS_IF &= ~bits;
    return old;
}
OSIrqFunction OS_GetIrqFunction(OSIrqMask bits) {
    for (int i = 0; i < 32; i++)
        if (bits & (1u << i))
            return callbacks[i];
    return NULL;
}
void *OS_GetInitArenaLo(OSArenaId id) {
    if (id != OS_ARENA_MAIN)
        abort();
    return arena;
}
void *OS_GetInitArenaHi(OSArenaId id) {
    if (id != OS_ARENA_MAIN)
        abort();
    return arena + ARENA_BYTES;
}
void OS_SetArenaLo(OSArenaId id, void *p) {
    if (id != OS_ARENA_MAIN || (uintptr_t)p < (uintptr_t)arena || (uintptr_t)p > hi)
        abort();
    lo = (uintptr_t)p;
}
void OS_SetArenaHi(OSArenaId id, void *p) {
    if (id != OS_ARENA_MAIN || (uintptr_t)p < lo || (uintptr_t)p > (uintptr_t)arena + ARENA_BYTES)
        abort();
    hi = (uintptr_t)p;
}

void OS_WaitVBlankIntr(void) {
    OS_WaitIrq(TRUE, OS_IE_V_BLANK);
}

void SIM_handleAssertionFailure(const char *file, unsigned line, const char *expr) {
    char b[256];
    snprintf(b, sizeof(b), "assertion %s:%u %s", file, line, expr);
    PSPNativeFatal(b);
}
void OS_IrqHandler(void) {
    PSPNativeFatal("unsupported direct DS network IRQ handler");
}
void OS_ResetSystem(u32 parameter) {
    char b[96];
    snprintf(b, sizeof(b), "reset requested %lu; native restart unsupported", (unsigned long)parameter);
    PSPNativeFatal(b);
}
void OS_SetDPermissionsForProtectionRegion(u32 mask, u32 flags) {
    printf("[NATIVE] unsupported DS cartridge protection %lx/%lx\n", (unsigned long)mask,
           (unsigned long)flags);
    abort();
}
void SVC_WaitByLoop(s32 count) {
    if (count > 0) {
        uint64_t us = ((uint64_t)(u32)count * 4000000u + OS_SYSTEM_CLOCK - 1) / OS_SYSTEM_CLOCK;
        while (us) {
            u32 part = us > 1000000 ? 1000000 : (u32)us;
            sceKernelDelayThread(part);
            us -= part;
        }
    }
}

/* The renderer computes the clip matrix lazily; the only SDK reader of the CLIPMTX_RESULT
   registers is G3X_GetClipMtx, wrapped here so a read always sees the current matrix. */
extern void G3SIM_EnsureClipMatrix(void);
extern int __real_G3X_GetClipMtx(void *m);
int __wrap_G3X_GetClipMtx(void *m) {
    G3SIM_EnsureClipMatrix();
    return __real_G3X_GetClipMtx(m);
}
