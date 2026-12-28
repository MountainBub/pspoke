// Exercise the same cache and retry path as both games on a synthetic ROM.
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef unsigned char u8;
typedef uint32_t u32;
typedef int32_t s32;
typedef int SceUID;
#define PSP_SMEM_High 1
#define OPT_ROM_CACHE
#define PSPOKE_FIELD_CACHE
#define ROM_CACHE_BLOCK 0x4000u
#define ROM_CACHE_BLOCKS 32
static unsigned char data[ROM_CACHE_BLOCK * 240 + 11];
static unsigned failedOpens;
static unsigned char field[ROM_CACHE_BLOCK * 160];
static unsigned available, resumes, allocated, shortOpens;
static u32 romSize = sizeof data;
static FILE *romStream;
static unsigned sceKernelMaxFreeMemSize(void) { return available; }
static int sceKernelAllocPartitionMemory(int p, const char *name, int type, unsigned n, void *addr) {
    assert(p == 2 && name && type == PSP_SMEM_High && !addr);
    assert(!allocated && n == sizeof field);
    return allocated = 1;
}
static void *sceKernelGetBlockHeadAddr(int id) { assert(id == 1); return field; }
static void sceKernelFreePartitionMemory(int id) { assert(id == 1 && allocated); allocated = 0; }
static unsigned sceKernelGetSystemTimeLow(void) { return 0; }
static void sceKernelDelayThread(unsigned us) { assert(us == 50000 || us == 100000); }
void PSPNativeMemLog(const char *fmt, ...) { assert(fmt); }
int PSPNativeResumedSince(unsigned *seen) {
    if (*seen == resumes) return 0;
    *seen = resumes;
    return 1;
}
static FILE *OpenRomStream(void) {
    if (failedOpens) {
        --failedOpens;
        return NULL;
    }
    FILE *f = tmpfile();
    unsigned size = romSize;
    if (shortOpens) {
        --shortOpens;
        size = 7;
    }
    assert(f && fwrite(data, 1, size, f) == size);
    return f;
}
#include "../../port/shared/rom_cache.h"
static void check(unsigned pos, unsigned n) {
    unsigned char out[ROM_CACHE_BLOCK + 10];
    assert(RomCachedRead(pos, out, n) == (s32)n);
    assert(!memcmp(out, data + pos, n));
}
int main(void) {
    for (unsigned i = 0; i < romSize; i++)
        data[i] = (i / ROM_CACHE_BLOCK) ^ (i % 251);
    romStream = OpenRomStream();
    for (unsigned high = 0; high < 2; ++high) {
        available = high ? 16 << 20 : 0;
        seekCount = readBlocks = 0;
        check(ROM_CACHE_BLOCK - 2, 6);
        assert(allocated == high && seekCount == 1 && readBlocks == 2);
        inField = 1;
        check(0, 10);
        assert(readBlocks == 2);
        inField = 0;
        for (int i = 2; i < 70; ++i)
            check(i * ROM_CACHE_BLOCK, 5);
        assert(seekCount == 1);
        check(0, 10);
        assert(readBlocks == (high ? 70 : 71));
        ++resumes;
        check(romSize - 11, 11);
        // Evicted field blocks still have a stale slot hint. Validate the tag.
        inField = 1;
        for (unsigned i = 1; i <= FIELD_BLOCKS; ++i)
            check(i * ROM_CACHE_BLOCK, 16);
        unsigned before = readBlocks;
        check(0, 16);
        assert(readBlocks == before + 1);

        // A short read after resume must never poison the next cache hit.
        ++resumes;
        shortOpens = 3;
        unsigned char out[16];
        assert(RomCachedRead(0, out, sizeof out) == sizeof out);
        assert(shortOpens == 3);
        assert(RomCachedRead(200 * ROM_CACHE_BLOCK, out, sizeof out) == -1);
        assert(!shortOpens);
        check(200 * ROM_CACHE_BLOCK, sizeof out);
        // Serve the cached prefix, but keep the resume pending across a second
        // failed request. The old descriptor still has readable bytes.
        unsigned edge = 201 * ROM_CACHE_BLOCK;
        ++resumes;
        failedOpens = 6;
        memset(out, 0xa5, sizeof out);
        assert(RomCachedRead(edge - 4, out, sizeof out) == 4);
        assert(!memcmp(out, data + edge - 4, 4) && failedOpens == 3);
        assert(RomCachedRead(edge, out + 4, 12) == -1);
        assert(!failedOpens);
        for (unsigned i = 4; i < sizeof out; ++i)
            assert(out[i] == 0xa5);
        // After storage returns, retry two short fills and publish only the third.
        shortOpens = 2;
        check(edge, 12);
        assert(!shortOpens);
        check(edge - 4, sizeof out);
        ResetRomCache();
        assert(!allocated && !inField);
    }
    // Logical read statistics belong to FS_ReadFile, not the cache.
    assert(!st_readCalls && !st_readBytes);
    fclose(romStream);
}
