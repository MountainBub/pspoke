#include "../../shared/ss_scenes.h"
#include <string.h>
#include "native_render.h"
#include <stdio.h>
#include <pspkernel.h>
#include <stdlib.h>
#include <malloc.h>
#ifndef PSP_NATIVE_PROBE_FRAMES
#define PSP_NATIVE_PROBE_FRAMES 0
#endif
static unsigned frames;
static unsigned frameLimit = PSP_NATIVE_PROBE_FRAMES;
static unsigned long long start, last, gameUs, audioUs, renderUs;
extern void PSPNativeVBlankFrameComplete(void);
extern void PSPNativeSoundAdvance(unsigned elapsedMicroseconds);
extern void PSPNativeInputGetRenderState(unsigned *, int *, int *, int *, int *);
extern void PSPNativeRenderGetTimings(unsigned *, unsigned *);
extern unsigned RenderStage(unsigned);
extern char PSPNativeOverlayText[128];
extern void PSPNativeG3GetProfile(unsigned *, unsigned *);
extern unsigned long long PSPNativeVBlankIdleTake(void);
extern void PSPNativeG3TexProfile(unsigned *, unsigned *, unsigned *, unsigned *, unsigned *);
extern void PSPNativeG3CacheStats(unsigned *, unsigned *, unsigned *, unsigned *, unsigned *, unsigned *,
                                  unsigned *);
extern void PSPNativeRenderGeProfile(unsigned *, unsigned *, unsigned *);
extern void PSPNativeG3ListCacheStats(unsigned *, unsigned *, unsigned *, unsigned *, unsigned *, unsigned *,
                                      unsigned *);
#include "../../shared/memlog.h"
/* [PERF] card-log line every 600 frames (ported from Platinum native-audio-app, 2026-09-13).
   Only counters the renderer already maintains; per-frame cost is a few adds. */
static struct {
    unsigned long long game, idle, audio, render, g3, ge3d, ge2d, bind, draw2d;
    unsigned texBinds, texHits, texMisses, texCmp, texEvict, fences, heapHigh, listHits, listRec,
        listHitVerts;
    unsigned long long winStart;
} perf;
#ifdef PSP_NATIVE_DEV
extern void FullDexTakeReads(unsigned *, unsigned *, unsigned *);
extern void PSPNativeReportBatch(int);
static struct {
    unsigned frame, interval, game, rom, blocks, seeks, previousPresent, previousGe3D, previousGe2D;
} framePeak;
static unsigned presentLast, ge3DLast, ge2DLast, ge3DWindow, ge2DWindow, fenceWindow;

static void LogFramePeak(void) {
    if (!framePeak.frame)
        return;
    PSPNativeMemLog("[FRAME-PEAK] frame=%u interval_us=%u update_us=%u rom_us=%u rom_blocks=%u "
                    "rom_seeks=%u prev_present_us=%u prev_ge3d_us=%u prev_ge2d_us=%u",
                    framePeak.frame, framePeak.interval, framePeak.game, framePeak.rom, framePeak.blocks,
                    framePeak.seeks, framePeak.previousPresent, framePeak.previousGe3D, framePeak.previousGe2D);
    framePeak.frame = framePeak.interval = 0;
}
#endif

static void PerfLine(void) {
    unsigned n = 600;
    unsigned long long now = sceKernelGetSystemTimeWide(), win = now - perf.winStart;
    perf.winStart = now;
    unsigned tEnt = 0, tBytes = 0;
    PSPNativeG3CacheStats(&tEnt, &tBytes, 0, 0, 0, 0, 0);
    unsigned lEnt = 0, lBytes = 0, lHigh = 0, lVol = 0;
    PSPNativeG3ListCacheStats(0, 0, &lEnt, &lBytes, 0, &lHigh, &lVol);
    PSPNativeMemLog(
        "[PERF] frames=%u fps=%.2f game_busy_us=%llu idle_us=%llu audio_us=%llu render_us=%llu g3_us=%llu "
        "ge3d_wait_us=%llu ge2d_wait_us=%llu bind_us=%llu draw2d_us=%llu tex_binds=%u tex_hits=%u "
        "tex_decodes=%u tex_evict=%u tex_fences=%u tex_cmp_kb=%u tex_cache=%u/%u list_hits=%u list_rec=%u "
        "list_hit_verts=%u list_cache=%u/%u list_high=%u list_volatile=%u list_broken=%u heap_used_high=%u",
        frames, win ? n * 1000000.0 / win : 0.0, (perf.game - perf.idle) / n, perf.idle / n, perf.audio / n,
        perf.render / n, perf.g3 / n, perf.ge3d / n, perf.ge2d / n, perf.bind / n, perf.draw2d / n,
        perf.texBinds, perf.texHits, perf.texMisses, perf.texEvict, perf.fences, perf.texCmp / 1024, tEnt,
        tBytes, perf.listHits, perf.listRec, perf.listHitVerts, lEnt, lBytes, lHigh, lVol & 0xffff,
        lVol >> 16, perf.heapHigh);
    perf.game = perf.idle = perf.audio = perf.render = perf.g3 = perf.ge3d = perf.ge2d = perf.bind =
        perf.draw2d = 0;
    perf.texBinds = perf.texHits = perf.texMisses = perf.texCmp = perf.texEvict = perf.fences = 0;
    perf.heapHigh = 0;
    perf.listHits = perf.listRec = perf.listHitVerts = 0;
}
void PSPNativeFrameInit(void) {
#if PSP_NATIVE_PROBE_FRAMES
    FILE *limitFile = fopen("probe-frame-limit.txt", "r");
    if (limitFile) {
        unsigned n;
        if (fscanf(limitFile, "%u", &n) != 1 || !n || n > 100000) {
            puts("[SS-PROBE] invalid frame bound");
            abort();
        }
        fclose(limitFile);
        frameLimit = n;
    }
#endif
    start = sceKernelGetSystemTimeWide();
    perf.winStart = start;
    int result = PSPNativeRenderInit();
    if (result) {
        printf("[NATIVE] renderer init failed %d\n", result);
        abort();
    }
#ifdef PSP_NATIVE_DEV
    PSPNativeReportBatch(1);
#endif
    if (PSPNativeRenderBegin())
        abort();
}
extern void PSPNativeWMPump(void);
void PSPNativeFrameComplete(void) {
    PSPNativeWMPump();
    unsigned long long now = sceKernelGetSystemTimeWide();
    if (last)
        gameUs += now - last;
#ifdef PSP_NATIVE_DEV
    // Attribute the worst interval to this update and the preceding present.
    static unsigned long long previousUpdate;
    unsigned romUs, blocks, seeks;
    FullDexTakeReads(&romUs, &blocks, &seeks);
    if (previousUpdate && now - previousUpdate > framePeak.interval) {
        framePeak.frame = frames;
        framePeak.interval = (unsigned)(now - previousUpdate);
        framePeak.game = (unsigned)(now - last);
        framePeak.rom = romUs;
        framePeak.blocks = blocks;
        framePeak.seeks = seeks;
        framePeak.previousPresent = presentLast;
        framePeak.previousGe3D = ge3DLast;
        framePeak.previousGe2D = ge2DLast;
    }
    previousUpdate = now;
#endif
    static unsigned long long lastAudio;
    unsigned long long elapsed = lastAudio ? now - lastAudio : 33333;
    lastAudio = now;
    PSPNativeSoundAdvance(elapsed > 66666 ? 66666 : (unsigned)elapsed);
    unsigned long long a = sceKernelGetSystemTimeWide();
    audioUs += a - now;
    /* Fast-forward: SELECT+SQUARE (input.c) runs the game clock at 2x; sound stays real-time. ">>" in the
       corner while on (DEV builds keep their fps counter there instead). */
    {
        extern unsigned PSPNativeInputFastForwardToggles(void);
        extern void PSPNativeVBlankSetSpeed(unsigned);
        static int ff;
        int on = PSPNativeInputFastForwardToggles() & 1;
        if (on != ff) {
            ff = on;
            PSPNativeVBlankSetSpeed(on ? 2 : 1);
            PSPNativeMemLog("[FF] fast-forward %s", on ? "on (2x)" : "off");
#ifndef PSP_NATIVE_DEV
            strcpy(PSPNativeOverlayText, on ? ">>" : "");
#endif
        }
    }
    unsigned keys;
    int mode, down, x, y;
    PSPNativeInputGetRenderState(&keys, &mode, &down, &x, &y);
    PSPNativeRenderSetInput(keys, mode, down, x, y);
    {
        extern int SSNativeBattleSubmenu(void);
        extern void SSLayout(int, int);
        if (SSNativeBattleSubmenu())
            SSLayout(SSBottom, 0);
    }
    int result = PSPNativeRenderPresentNoWait();
    if (result) {
        printf("[NATIVE] unsupported renderer state %d\n", result);
        abort();
    }
#ifdef PSP_NATIVE_FRAME_DUMP
    /* TEST ONLY (alpha-3D check): raw engine A, engine B and 3D RGBA buffers at chosen frames. */
    {
        unsigned f = PSPNativeRenderFrameCount();
        if ((f >= PSP_NATIVE_DUMP_A0 && f < PSP_NATIVE_DUMP_A1 && !(f % PSP_NATIVE_DUMP_STEP)) ||
            (f >= PSP_NATIVE_DUMP_B0 && f < PSP_NATIVE_DUMP_B1 && !(f % PSP_NATIVE_DUMP_STEP))) {
            extern void *sceGeEdramGetAddr(void);
            char name[64];
            snprintf(name, 64, "dump%05u.raw", f);
            FILE *fp = fopen(name, "wb");
            if (fp) {
                const unsigned char *b = (const unsigned char *)sceGeEdramGetAddr();
                fwrite(b + 0x158000, 1, 256 * 192 * 4, fp);
                fwrite(b + 0x188000, 1, 256 * 192 * 4, fp);
                fwrite(b + 0x110000, 1, 256 * 192 * 4, fp);
                fclose(fp);
            }
        }
    }
#endif
    unsigned long long present = sceKernelGetSystemTimeWide() - a;
    renderUs += present;
#ifdef PSP_NATIVE_DEV
    unsigned fences;
    PSPNativeRenderGeProfile(&ge2DLast, &ge3DLast, &fences);
    ge2DWindow += ge2DLast;
    ge3DWindow += ge3DLast;
    fenceWindow += fences;
    presentLast = (unsigned)present;
#endif
    frames++;
    if (frames % 10 == 0) {
        struct mallinfo mi = mallinfo();
        if ((unsigned)mi.uordblks > perf.heapHigh)
            perf.heapHigh = mi.uordblks;
    }
    if (frames % 30 == 0) {
        unsigned long long us = sceKernelGetSystemTimeWide() - start;
#ifdef PSP_NATIVE_DEV
        static unsigned long long lastUs;
        unsigned long long win = us - lastUs;
        {
            lastUs = us;
            snprintf(PSPNativeOverlayText, 128, "%4.1f fps", win ? 30000000.0 / win : 0.0);
        }
#endif

#ifdef PSP_NATIVE_DEV
        {
            unsigned rb = 0, twod = 0;
            PSPNativeRenderGetTimings(&rb, &twod);
            unsigned g3us = 0, g3n = 0;
            PSPNativeG3GetProfile(&g3us, &g3n);
            unsigned long long idle = PSPNativeVBlankIdleTake();
            unsigned tb = 0, th = 0, tm = 0, tc = 0, te = 0;
            PSPNativeG3TexProfile(&tb, &th, &tm, &tc, &te);
            const unsigned ge2 = ge2DWindow, ge3 = ge3DWindow, gf = fenceWindow;
            ge2DWindow = ge3DWindow = fenceWindow = 0;
            unsigned lh = 0, lr = 0, le = 0, lb = 0, lv = 0;
            PSPNativeG3ListCacheStats(&lh, &lr, &le, &lb, &lv, 0, 0);
            printf("[NATIVE-FRAME] updates=%u elapsed_us=%llu render=%u average_fps=%.2f window_game_us=%llu "
                   "idle_us=%llu audio_us=%llu render_us=%llu readback_us=%u bind_us=%u draw2d_us=%u "
                   "g3_us=%u g3_calls=%u ge3d_wait_us=%u ge2d_wait_us=%u tex_binds=%u tex_hits=%u "
                   "tex_decodes=%u tex_evict=%u tex_fences=%u tex_cmp_kb=%u list_hits=%u list_rec=%u "
                   "list_hit_verts=%u list_cache=%u/%u\n",
                   frames, us, PSPNativeRenderFrameCount(), us ? frames * 1000000.0 / us : 0.0, gameUs / 30,
                   idle / 30, audioUs / 30, renderUs / 30, rb, RenderStage(0), RenderStage(1), g3us / 30,
                   g3n / 30, ge3 / 30, ge2 / 30, tb, th, tm, te, gf, tc / 1024, lh, lr, lv, le, lb);
            // Share the peak report's card write. The last 30 frames isolate
            // steady animation from earlier movie and ROM loading costs.
            if (frames % 300 == 0) {
                unsigned long long busy = gameUs > idle ? gameUs - idle : 0;
                PSPNativeMemLog("[FRAME-WINDOW] end=%u n=30 fps=%.2f busy_us=%llu idle_us=%llu "
                                "audio_us=%llu render_us=%llu ge3d_wait_us=%u ge2d_wait_us=%u binds=%u",
                                frames, win ? 30000000.0 / win : 0.0, busy / 30, idle / 30,
                                audioUs / 30, renderUs / 30, ge3 / 30, ge2 / 30, tb / 30);
            }
            perf.game += gameUs;
            perf.idle += idle;
            perf.audio += audioUs;
            perf.render += renderUs;
            perf.g3 += g3us;
            perf.ge3d += ge3;
            perf.ge2d += ge2;
            perf.bind += RenderStage(0) * 30ULL;
            perf.draw2d += RenderStage(1) * 30ULL;
            perf.texBinds += tb;
            perf.texHits += th;
            perf.texMisses += tm;
            perf.texCmp += tc;
            perf.texEvict += te;
            perf.fences += gf;
            perf.listHits += lh;
            perf.listRec += lr;
            perf.listHitVerts += lv;
        }
#endif

        gameUs = audioUs = renderUs = 0;
    }
#ifdef PSP_NATIVE_DEV /* on-screen counter and timing lines: DEV builds only */
    if (frames % 300 == 0)
        LogFramePeak();
    if (frames % 600 == 0) {
        unsigned long long us = sceKernelGetSystemTimeWide() - start;
        PSPNativeMemLog("[FPS] updates=%u average_fps=%.2f", frames, us ? frames * 1000000.0 / us : 0.0);
        PerfLine();
        extern void PSPNativeTexDirtyLine(unsigned);
        PSPNativeTexDirtyLine(600);
    }
#endif
    {
        extern int PSPNativeInputQuitRequested(void);
        extern int PSPNativeBackupIdleFor(
            unsigned long long); /* L+R+SELECT: back to the PSP menu, never mid-save */
        if (PSPNativeInputQuitRequested() && PSPNativeBackupIdleFor(2000000ULL)) {
#ifdef PSP_NATIVE_DEV
            LogFramePeak();
#endif
            PSPNativeMemLog("[QUIT] L+R+SELECT: exiting to the PSP menu");
#ifdef PSP_NATIVE_DEV
            PSPNativeReportBatch(0);
#endif
            sceKernelExitGame();
            return;
        }
    }
#ifdef PSP_NATIVE_DEV
    PSPNativeReportBatch(0);
#endif
    if (frameLimit && frames >= frameLimit) {
        puts("[NATIVE-FRAME] clean bounded probe exit");
        sceKernelExitGame();
        return;
    }
    PSPNativeVBlankFrameComplete();
#ifdef PSP_NATIVE_DEV
    PSPNativeReportBatch(1);
#endif
    if (PSPNativeRenderBegin())
        abort();
    last = sceKernelGetSystemTimeWide();
}
