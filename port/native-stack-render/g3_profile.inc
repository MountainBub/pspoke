// Private to frontend.cpp. Disabled instrumentation compiles to no-ops.
unsigned g3ProfUs = 0, g3ProfCalls = 0;
extern "C" void PSPNativeG3GetProfile(unsigned *us, unsigned *calls) {
    if (us)
        *us = g3ProfUs;
    if (calls)
        *calls = g3ProfCalls;
    g3ProfUs = 0;
    g3ProfCalls = 0;
}

#ifdef PSP_NATIVE_G3_STATS
/* Diagnostic only (never in a release build): per-frame command histogram and display-list
   repetition statistics, printed every 30 SWAPBUFFERS. */
#include <cstdio>
static unsigned g3StatList[64], g3StatImm[64], g3StatFrames, g3StatLists, g3StatBytes, g3StatSame,
    g3StatChanged, g3StatNew;
unsigned g3CatUs[4], g3CatN[4], g3OpUs[64], g3OpN[64],
    g3HitUs[4];                        /* hit sub-steps: 0 compare,1 state,2 draw,3 restore */
extern "C" unsigned g3DrawUs, g3DrawN; /* 0 hit,1 record,2 plain,3 immediate */
struct G3ListRec {
    const void *ptr;
    unsigned size, hash;
};
static G3ListRec g3ListsA[2048], g3ListsB[2048];
static G3ListRec *g3Prev = g3ListsA, *g3Cur = g3ListsB;
static unsigned g3PrevN, g3CurN;
static u8 GetNumParamsFromCommandType(draw_command_type_t);
static u8 GetParamSizeFromCommandType(draw_command_type_t);
static const char *const g3OpName[48] = {
    "nop",   "D0",    "D1",     "D2",     "D3",     "MODE",  "PUSH",  "POP",   "STORE", "RESTORE",
    "IDENT", "SCALE", "TRANS",  "LOAD44", "LOAD43", "MUL33", "MUL43", "MUL44", "COLOR", "N",
    "T",     "VTX",   "V10",    "V16",    "VXY",    "VXZ",   "VYZ",   "VDIFF", "PATTR", "TEXP",
    "TPLT",  "MDA",   "MSE",    "LVEC",   "LCOL",   "BEGIN", "END",   "SWAP",  "VIEW",  "BOX",
    "POS",   "VEC",   "DIFAMB", "SPEEMI", "SHIN",   "DUMMY", "LIST",  "?"};
static void G3StatsDump(const void *ptr, unsigned size, unsigned hash) {
    char line[700];
    int n = snprintf(line, sizeof line, "[G3-DUMP] f=%u ptr=%p size=%u hash=%08x ops=", g3StatFrames, ptr,
                     size, hash);
    const unsigned char *p = (const unsigned char *)ptr;
    unsigned off = 0;
    int last = -1, run = 0;
    auto emit = [&]() {
        if (last < 0)
            return;
        if (n < (int)sizeof line - 40) {
            if (run > 1)
                n += snprintf(line + n, sizeof line - n, "%s*%d ", g3OpName[last], run);
            else
                n += snprintf(line + n, sizeof line - n, "%s ", g3OpName[last]);
        }
    };
    while (off + 4 <= size) {
        unsigned w = *(const unsigned *)(p + off);
        off += 4;
        for (int i = 0; i < 4; i++) {
            unsigned op = (w >> (i * 8)) & 255;
            draw_command_type_t t = DecodeG3Op(op);
            int ti = t > 47 ? 47 : (int)t;
            if (ti == last)
                run++;
            else {
                emit();
                last = ti;
                run = 1;
            }
            int np = GetNumParamsFromCommandType(t), ps = GetParamSizeFromCommandType(t);
            /* packed param bytes: VTX16 (2 params of 2 bytes), matrices etc.: use the decoder's own param
             * sizes */
            if (t == DRAW_CMD_G3_VTX16 || t == DRAW_CMD_G3_VTX)
                off += 8;
            else if (t == DRAW_CMD_G3_VTXXY || t == DRAW_CMD_G3_VTXXZ || t == DRAW_CMD_G3_VTXYZ)
                off += 4;
            else
                off += np * ps;
        }
    }
    emit();
    printf("%s\n", line);
}
static void G3StatsList(const void *ptr, unsigned size) {
#ifndef PSP_NATIVE_G3_STATS_LISTS
    g3StatLists++;
    g3StatBytes += size;
    return;
#endif
    unsigned h = 2166136261u;
    const unsigned *w = (const unsigned *)ptr;
    for (unsigned i = 0; i < size / 4; i++)
        h = (h ^ w[i]) * 16777619u;
    g3StatLists++;
    g3StatBytes += size;
    bool found = false;
    for (unsigned i = 0; i < g3PrevN; i++)
        if (g3Prev[i].ptr == ptr && g3Prev[i].size == size) {
            found = true;
            if (g3Prev[i].hash == h)
                g3StatSame++;
            else
                g3StatChanged++;
            break;
        }
    if (!found)
        g3StatNew++;
    if (g3CurN < 2048)
        g3Cur[g3CurN++] = {ptr, size, h};
    if (g3StatFrames == 1200 || g3StatFrames == 1201)
        G3StatsDump(ptr, size, h);
}
static void G3StatsSwap() {
    G3ListRec *t = g3Prev;
    g3Prev = g3Cur;
    g3Cur = t;
    g3PrevN = g3CurN;
    g3CurN = 0;
    if (++g3StatFrames % 30)
        return;
    printf("[G3-STATS] content: hits/frame=%u stores/frame=%u bytes=%u\n", contentHits / 30,
           contentStores / 30, contentBytes);
    contentHits = contentStores = 0;
    printf("[G3-STATS] frames=%u lists/frame=%u bytes/frame=%u same=%u changed=%u new=%u\n", g3StatFrames,
           g3StatLists / 30, g3StatBytes / 30, g3StatSame / 30, g3StatChanged / 30, g3StatNew / 30);
    printf("[G3-STATS] us/frame: hit=%u(%u) record=%u(%u) plain=%u(%u) imm=%u(%u) draw=%u(%u)\n",
           g3CatUs[0] / 30, g3CatN[0] / 30, g3CatUs[1] / 30, g3CatN[1] / 30, g3CatUs[2] / 30, g3CatN[2] / 30,
           g3CatUs[3] / 30, g3CatN[3] / 30, g3DrawUs / 30, g3DrawN / 30);
    printf("[G3-STATS] hit sub-steps us/frame: compare=%u state=%u draw=%u restore=%u | misses/frame "
           "bytes=%u state=%u nosrc=%u\n",
           g3HitUs[0] / 30, g3HitUs[1] / 30, g3HitUs[2] / 30, g3HitUs[3] / 30, listMissBytes / 30,
           listMissState / 30, listMissNoSrc / 30);
    memset(g3HitUs, 0, sizeof g3HitUs);
    listMissBytes = listMissState = listMissNoSrc = 0;
    {
        char line[600];
        int n = snprintf(line, sizeof line, "[G3-STATS] generic-op us/frame:");
        for (int i = 0; i < 64; i++)
            if (g3OpN[i])
                n += snprintf(line + n, sizeof line - n, " %s=%u(%u)", g3OpName[i < 48 ? i : 47],
                              g3OpUs[i] / 30, g3OpN[i] / 30);
        printf("%s\n", line);
    }
    memset(g3OpUs, 0, sizeof g3OpUs);
    memset(g3OpN, 0, sizeof g3OpN);
    memset(g3CatUs, 0, sizeof g3CatUs);
    memset(g3CatN, 0, sizeof g3CatN);
    g3DrawUs = g3DrawN = 0;
    char line[512];
    int n = 0;
    n += snprintf(line + n, sizeof line - n, "[G3-STATS] list:");
    for (int i = 0; i < 64; i++)
        if (g3StatList[i])
            n += snprintf(line + n, sizeof line - n, " %d=%u", i, g3StatList[i] / 30);
    printf("%s\n", line);
    n = 0;
    n += snprintf(line + n, sizeof line - n, "[G3-STATS] imm:");
    for (int i = 0; i < 64; i++)
        if (g3StatImm[i])
            n += snprintf(line + n, sizeof line - n, " %d=%u", i, g3StatImm[i] / 30);
    printf("%s\n", line);
    memset(g3StatList, 0, sizeof g3StatList);
    memset(g3StatImm, 0, sizeof g3StatImm);
    g3StatLists = g3StatBytes = g3StatSame = g3StatChanged = g3StatNew = 0;
}
#define G3STAT_LIST(t) (g3StatList[(t) & 63]++)
#define G3STAT_IMM(t) (g3StatImm[(t) & 63]++)
#define G3CAT_BEGIN() unsigned catT0 = sceKernelGetSystemTimeLow()
#define G3OP_SAMPLE() ((void)0)
#define G3OP_RUN(call) call
#define G3CAT_END(c) (g3CatUs[c] += sceKernelGetSystemTimeLow() - catT0, g3CatN[c]++)
#elif defined(PSP_NATIVE_G3_HWPROF)
/* Hardware profile (card log): time one display list in eight by category, and every op of a
   sampled plain/record list. Two timer syscalls per sampled list only. */
#include "../shared/memlog.h"
static unsigned hwCatUs[3], hwCatN[3], hwCatAll[3], hwListN, hwFrames, hwImmUs, hwOpUs[64], hwOpN[64];
extern "C" unsigned g3DrawUs, g3DrawN;
extern unsigned g3HwDrawAll;
#define G3CAT_BEGIN()                                                                                        \
    bool catS = ((++hwListN) & 7) == 0;                                                                      \
    unsigned catT0 = catS ? sceKernelGetSystemTimeLow() : 0
/* Per-op timing: one list in 256 (x256 scaling), on every decode path (fast-decoded ops never reached the old
   generic-path timer, so the op line was empty). Type captured before the handler may rewrite it. */
#define G3OP_SAMPLE() bool opS = (hwListN & 255) == 0
#define G3OP_RUN(call)                                                                                       \
    do {                                                                                                     \
        if (opS) {                                                                                           \
            unsigned ty_ = tempMsg.type & 63, ot_ = sceKernelGetSystemTimeLow();                             \
            call;                                                                                            \
            hwOpUs[ty_] += sceKernelGetSystemTimeLow() - ot_;                                                \
            hwOpN[ty_]++;                                                                                    \
        } else {                                                                                             \
            call;                                                                                            \
        }                                                                                                    \
    } while (0)
#define G3CAT_END(c)                                                                                         \
    (hwCatAll[c]++, catS ? (hwCatUs[c] += sceKernelGetSystemTimeLow() - catT0, hwCatN[c]++) : 0u)
#define G3STAT_LIST(t) ((void)0)
#define G3STAT_IMM(t) ((void)0)
static inline void G3StatsList(const void *, unsigned) {}
#ifdef OPT_TEX_DIRTY
extern "C" void PSPNativeTexDirtyLine(unsigned);
#endif
static unsigned HwEst(unsigned c) {
    return hwCatN[c] ? (unsigned)((unsigned long long)hwCatUs[c] * hwCatAll[c] / hwCatN[c]) : 0;
}
static void G3StatsSwap() {
    if (++hwFrames % 600)
        return;
    PSPNativeMemLog(
        "[G3HW] us/frame hit=%u(%u) record=%u(%u) plain=%u(%u) imm=%u draw=%u(%u) content_hits=%u",
        HwEst(0) / 600, hwCatAll[0] / 600, HwEst(1) / 600, hwCatAll[1] / 600, HwEst(2) / 600,
        hwCatAll[2] / 600, hwImmUs / 600,
        g3DrawN ? (unsigned)((unsigned long long)g3DrawUs * g3HwDrawAll / g3DrawN / 600) : 0,
        g3HwDrawAll / 600, contentHits / 600);
    static const char *const nm[48] = {
        "nop",   "D0",    "D1",     "D2",     "D3",     "MODE",  "PUSH",  "POP",   "STORE", "RESTORE",
        "IDENT", "SCALE", "TRANS",  "LOAD44", "LOAD43", "MUL33", "MUL43", "MUL44", "COLOR", "N",
        "T",     "VTX",   "V10",    "V16",    "VXY",    "VXZ",   "VYZ",   "VDIFF", "PATTR", "TEXP",
        "TPLT",  "MDA",   "MSE",    "LVEC",   "LCOL",   "BEGIN", "END",   "SWAP",  "VIEW",  "BOX",
        "POS",   "VEC",   "DIFAMB", "SPEEMI", "SHIN",   "DUMMY", "LIST",  "?"};
    char line[640];
    int n = snprintf(line, sizeof line, "[G3HW] sampled-list op us/frame(x256):");
    for (int i = 0; i < 64; i++) {
        unsigned us = (unsigned)((unsigned long long)hwOpUs[i] * 256 / 600),
                 cnt = (unsigned)((unsigned long long)hwOpN[i] * 256 / 600);
        if (us >= 5 && n < (int)sizeof line - 32)
            n += snprintf(line + n, sizeof line - n, " %s=%u(%u)", nm[i < 48 ? i : 47], us, cnt);
    }
    PSPNativeMemLog("%s", line);
#ifdef OPT_TEX_DIRTY
    PSPNativeTexDirtyLine(600);
#endif
    memset(hwCatUs, 0, sizeof hwCatUs);
    memset(hwCatN, 0, sizeof hwCatN);
    memset(hwCatAll, 0, sizeof hwCatAll);
    memset(hwOpUs, 0, sizeof hwOpUs);
    memset(hwOpN, 0, sizeof hwOpN);
    hwImmUs = 0;
    g3DrawUs = g3DrawN = 0;
    g3HwDrawAll = 0;
    contentHits = contentStores = 0;
}
#else
#define G3OP_SAMPLE() ((void)0)
#define G3OP_RUN(call) call
#define G3CAT_BEGIN() ((void)0)
#define G3CAT_END(c) ((void)0)
#define G3STAT_LIST(t) ((void)0)
#define G3STAT_IMM(t) ((void)0)
static inline void G3StatsList(const void *, unsigned) {}
static inline void G3StatsSwap() {}
#endif
