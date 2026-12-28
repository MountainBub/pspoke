// Exercise the real generation table. Only the DS SDK copy primitives are stubs.
#include <assert.h>
#include <stdint.h>
#include <string.h>
typedef uint32_t u32;
typedef void (*MIDmaCallback)(void *);
unsigned char s_HW_LCDC_VRAM[0xA4000];
static void copy(const void *src, void *dst, u32 n);
#define MIi_CpuCopy16 copy
#define MIi_CpuCopy32 copy
#define MI_DmaCopy16(id,s,d,n) (assert(!(id)), copy(s,d,n))
#define MI_DmaCopy32(id,s,d,n) (assert(!(id)), copy(s,d,n))
#define MI_DmaCopy32Async(id,s,d,n,cb,arg) do { assert(!(id)); copy(s,d,n); (cb)(arg); } while (0)
#include "../../port/native-audio-app/vram_dirty.c"
#include "../../port/shared/translated_memory.h"

static unsigned before;
static void copy(const void *src, void *dst, u32 n) {
    // The renderer must see a dirty page even during the copy.
    assert(PSPNativeVramPageGen[0] == before + 1);
    assert(PSPNativeVramPageGen[1] == before + 1);
    memcpy(dst, src, n);
}
static void complete(void *arg) { ++*(int *)arg; }

int main(void) {
    uintptr_t base = (uintptr_t)s_HW_LCDC_VRAM;
    PSPNativeVramDirty((void *)base, 0);
    PSPNativeVramDirty((void *)(base - 4), 4);
    PSPNativeVramDirty((void *)(base + kVramBytes), 1);
    assert(!PSPNativeVramDirtyCalls);
    unsigned expected[kVramPages] = {0};
    // Check both sides of every page boundary against a byte-wise reference.
    for (int edge = 0; edge <= kVramBytes; edge += 4096) {
        for (int delta = -4; delta <= 1; ++delta) {
            int start = edge + delta;
            unsigned gen = PSPNativeVramGen;
            PSPNativeVramDirty((void *)(base + start), 4);
            int touches = start < kVramBytes && start + 4 > 0;
            assert(PSPNativeVramGen == gen + touches);
            for (int i = start; i < start + 4; ++i)
                if (i >= 0 && i < kVramBytes)
                    expected[i / 4096] = gen + 1;
            assert(!memcmp(expected, PSPNativeVramPageGen, sizeof expected));
        }
    }
    vram_st8(base, 25);
    assert(ld8(base) == 25 && PSPNativeVramPageGen[0] == PSPNativeVramGen);
    vram_st16(base + 4095, 0x1234);
    assert(ld16(base + 4095) == 0x1234 && PSPNativeVramPageGen[1] == PSPNativeVramGen);
    vram_st32(base + 4095, 0x12345678);
    assert(ld32(base + 4095) == 0x12345678);
    assert(PSPNativeVramPageGen[0] == PSPNativeVramGen);
    assert(PSPNativeVramPageGen[1] == PSPNativeVramGen);

    unsigned char *dst = s_HW_LCDC_VRAM + 4092;
    unsigned char src[8];
    int completed = 0;
    for (int op = 0; op < 6; ++op) {
        memset(src, op + 1, sizeof src);
        before = PSPNativeVramGen;
        switch (op) {
        case 0: PSPNativeVramW_memset(dst, op + 1, 8); break;
        case 1: PSPNativeVramW_MIi_CpuCopy16(src, dst, 8); break;
        case 2: PSPNativeVramW_MIi_CpuCopy32(src, dst, 8); break;
        case 3: PSPNativeVramW_MI_DmaCopy16(0, src, dst, 8); break;
        case 4: PSPNativeVramW_MI_DmaCopy32(0, src, dst, 8); break;
        case 5: PSPNativeVramW_MI_DmaCopy32Async(0, src, dst, 8, complete, &completed); break;
        }
        assert(!memcmp(src, dst, 8));
        assert(PSPNativeVramGen == before + 2);
        assert(PSPNativeVramPageGen[0] == before + 2);
        assert(PSPNativeVramPageGen[1] == before + 2);
    }
    assert(completed == 1);
}
