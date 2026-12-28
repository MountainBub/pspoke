#pragma once
// Both NitroFS adapters supply romSize, romStream and OpenRomStream.
// The caller serializes fills and stream changes.
#if defined(PSPOKE_FIELD_CACHE) && !defined(OPT_ROM_CACHE)
void FullDexTakeReads(unsigned *us, unsigned *blocks, unsigned *seeks) {
    *us = *blocks = *seeks = 0;
}
#endif
#ifdef OPT_ROM_CACHE
static unsigned char generalCache[ROM_CACHE_BLOCKS][ROM_CACHE_BLOCK] __attribute__((aligned(16)));
#ifdef PSPOKE_FIELD_CACHE
// Keep field resources resident across menu/battle loads. Allocate outside
// the renderer heap, with a fallback to the original cache on low memory.
#define FIELD_BLOCKS 160
static unsigned char (*fieldCache)[ROM_CACHE_BLOCK];
static SceUID fieldMemory = -1;
static volatile int inField;
static u8 blockSlot[8192]; // 128 MiB ROM. Validate tags even after eviction.
static void StartFieldCache(void) {
    if (fieldMemory >= 0 || sceKernelMaxFreeMemSize() < 12 * 1024 * 1024)
        return;
    fieldMemory =
        sceKernelAllocPartitionMemory(2, "field-rom", PSP_SMEM_High, FIELD_BLOCKS * ROM_CACHE_BLOCK, NULL);
    if (fieldMemory >= 0)
        fieldCache = sceKernelGetBlockHeadAddr(fieldMemory);
}
#else
#define FIELD_BLOCKS 0
#endif
#define TOTAL_BLOCKS (ROM_CACHE_BLOCKS + FIELD_BLOCKS)
static unsigned char *BlockData(int slot) {
#ifdef PSPOKE_FIELD_CACHE
    if (slot >= ROM_CACHE_BLOCKS)
        return fieldCache[slot - ROM_CACHE_BLOCKS];
#endif
    return generalCache[slot];
}
static u32 romCacheTag[TOTAL_BLOCKS];
static u32 romCacheLen[TOTAL_BLOCKS];
static u32 romCacheLRU[TOTAL_BLOCKS];
static u32 romCacheClock;
static int romCacheInit;
static u32 nextStreamOffset = 0xffffffffu;
#ifdef PSPOKE_FIELD_CACHE
static unsigned readUs, readBlocks, seekCount;
void FullDexTakeReads(unsigned *us, unsigned *blocks, unsigned *seeks) {
    *us = readUs;
    *blocks = readBlocks;
    *seeks = seekCount;
    readUs = readBlocks = seekCount = 0;
}
#endif
#define CACHE_EMPTY 0xffffffffu
static unsigned st_readCalls, st_blockHit, st_blockMiss;
static unsigned long long st_readBytes;
#ifdef PSPOKE_FIELD_CACHE
#include "rom_read.h"
#endif
static s32 RomCachedRead(u32 pos, void *dst, u32 len) {
    if (!romCacheInit) {
        nextStreamOffset = CACHE_EMPTY;
        for (int i = 0; i < TOTAL_BLOCKS; i++)
            romCacheTag[i] = CACHE_EMPTY;
#ifdef PSPOKE_FIELD_CACHE
        StartFieldCache();
#endif
        romCacheInit = 1;
    }
    unsigned char *out = dst;
    u32 done = 0;
    while (done < len) {
        u32 p = pos + done, base = p & ~(ROM_CACHE_BLOCK - 1);
        int slot = -1;
        int first = 0, limit = ROM_CACHE_BLOCKS;
#ifdef PSPOKE_FIELD_CACHE
        unsigned key = (base / ROM_CACHE_BLOCK) & 8191;
        int candidate = blockSlot[key];
        if (romCacheTag[candidate] == base)
            slot = candidate;
        if (inField && fieldCache) {
            first = ROM_CACHE_BLOCKS;
            limit = TOTAL_BLOCKS;
            // Promote a previously shared block without another device read.
            if (slot >= 0 && slot < first) {
                int dst = first;
                for (int i = first + 1; i < limit; i++)
                    if (romCacheLRU[i] < romCacheLRU[dst])
                        dst = i;
                memcpy(BlockData(dst), BlockData(slot), romCacheLen[slot]);
                romCacheTag[dst] = base;
                romCacheLen[dst] = romCacheLen[slot];
                romCacheTag[slot] = CACHE_EMPTY;
                romCacheLRU[slot] = 0;
                blockSlot[key] = dst;
                slot = dst;
            }
        }
#else
        for (int i = 0; i < ROM_CACHE_BLOCKS; i++)
            if (romCacheTag[i] == base) {
                slot = i;
                break;
            }
#endif
        if (slot < 0) {
            slot = first;
            for (int i = first + 1; i < limit; i++)
                if (romCacheLRU[i] < romCacheLRU[slot])
                    slot = i;
            u32 want = ROM_CACHE_BLOCK;
            if ((uint64_t)base + want > romSize)
                want = romSize > base ? romSize - base : 0;
            static unsigned seen;
            extern int PSPNativeResumedSince(unsigned *);
            // Keep a failed resume pending so the next miss cannot reuse the old stream.
            unsigned next = seen;
            int reopen = PSPNativeResumedSince(&next);
#ifdef PSPOKE_FIELD_CACHE
            int seek = reopen || base != nextStreamOffset;
            nextStreamOffset = CACHE_EMPTY;
            unsigned readStart = sceKernelGetSystemTimeLow();
            romCacheTag[slot] = CACHE_EMPTY;
            if (!FillRomBlock(&romStream, OpenRomStream, BlockData(slot), base, want, seek, reopen))
                return done ? (s32)done : -1;
            size_t got = want;
#else
            /* A sticky EOF/error flag left by an earlier read must not short-circuit this one (the original
               per-read code cleared it; on SoulSilver dropping this silenced the sound banks). */
            if (reopen) {
                nextStreamOffset = CACHE_EMPTY;
                FILE *s = OpenRomStream();
                if (s) {
                    fclose(romStream);
                    romStream = s;
                } else {
                    romCacheTag[slot] = CACHE_EMPTY;
                    return done ? (s32)done : -1;
                }
            }
            clearerr(romStream);
            // Cache hits leave the shared stream untouched. Only successful
            // fills establish its next position, including across file handles.
            int seek = base != nextStreamOffset;
            nextStreamOffset = CACHE_EMPTY;
            if (seek && fseek(romStream, (long)base, SEEK_SET)) {
                romCacheTag[slot] = CACHE_EMPTY;
                return done ? (s32)done : -1;
            }
            size_t got = want ? fread(BlockData(slot), 1, want, romStream) : 0;
            /* Error OR an unexpected short read: never cache a poisoned block (want is already clamped at the
               ROM end, so a full read always has got == want). */
            if (want && (ferror(romStream) || got != want)) {
                clearerr(romStream);
                romCacheTag[slot] = CACHE_EMPTY;
                return done ? (s32)done : -1;
            }
#endif
            seen = next;
            nextStreamOffset = base + (u32)got;
#ifdef PSPOKE_FIELD_CACHE
            readUs += sceKernelGetSystemTimeLow() - readStart;
            readBlocks++;
            seekCount += seek;
#endif
            romCacheTag[slot] = base;
            romCacheLen[slot] = (u32)got;
            st_blockMiss++;
#ifdef PSPOKE_FIELD_CACHE
            blockSlot[key] = slot;
#endif
        } else
            st_blockHit++;
        romCacheLRU[slot] = ++romCacheClock;
        u32 off = p - base;
        if (off >= romCacheLen[slot])
            break;
        u32 avail = romCacheLen[slot] - off, chunk = len - done;
        if (chunk > avail)
            chunk = avail;
        memcpy(out + done, BlockData(slot) + off, chunk);
        done += chunk;
        if (romCacheLen[slot] < ROM_CACHE_BLOCK)
            break;
    }
    return (s32)done;
}
#endif
static void ResetRomCache(void) {
#ifdef OPT_ROM_CACHE
    romCacheInit = 0;
    memset(romCacheLRU, 0, sizeof romCacheLRU);
#ifdef PSPOKE_FIELD_CACHE
    if (fieldMemory >= 0)
        sceKernelFreePartitionMemory(fieldMemory);
    fieldMemory = -1;
    fieldCache = NULL;
    inField = 0;
#endif
#endif
}
