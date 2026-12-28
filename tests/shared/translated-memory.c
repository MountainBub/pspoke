#include <assert.h>
#include <stdint.h>
#include <string.h>

unsigned char s_HW_LCDC_VRAM[0xA4000];
static uintptr_t address;
static uint32_t size, calls;
void PSPNativeVramDirty(const void *dest, uint32_t n) {
    address = (uintptr_t)dest;
    size = n;
    calls++;
}
#include "../../port/shared/translated_memory.h"

int main(void) {
    uint32_t ordinary = 0;
    vram_st32((uintptr_t)&ordinary, 42);
    assert(ordinary == 42 && calls == 0);
    uintptr_t base = (uintptr_t)s_HW_LCDC_VRAM;
    vram_st8(base, 0x123);
    assert(ld8(base) == 0x23 && address == base && size == 1 && calls == 1);
    vram_st16(base + 0xA4000 - 2, 0xabcd);
    assert(ld16(base + 0xA4000 - 2) == 0xabcd && size == 2 && calls == 2);
    // Unaligned store spanning two physical generation pages.
    vram_st32(base + 4095, 0x12345678);
    assert(ld32(base + 4095) == 0x12345678 && address == base + 4095 && size == 4 && calls == 3);
}
