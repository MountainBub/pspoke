#ifdef __PSP__
#include <nitro/types.h>
#else
#include <cstdint>
using u32 = std::uint32_t;
#endif
#include "../../port/native-stack-render/lighting.h"
#include <cassert>

int main() {
    using namespace Lighting;
    // The list clears its tilemap under a full-strength 0x08ee fade.
    // Check both directions, including the frames between pages.
    const unsigned transition[] = {0x28e8, 0x08ee, 0x2fef, 0x2fea, 0x2fef, 0x08ee, 0x28e8};
    for (unsigned control : transition) {
        assert(dexFade(control));
        assert(protectedPixel(control, 0) == 128 && protectedPixel(control, 4) == 128);
        assert(!protectedPixel(control, 3) && !protectedPixel(control, 5));
    }
    static_assert(!protectedPixel(0x08ee, 1) && !protectedPixel(0x08ee, 2));
    static_assert(!dexFade(0x08ef) && !dexFade(0x08fe));
    static_assert(dexFade(0x08e8) && dexFade(0x2fea));
    static_assert(!dexFade(0x2f6a) && !dexFade(0xff));
    static_assert(protectedPixel(0x28, 1) == 128 && protectedPixel(0x2a, 1) == 0);
    static_assert(protectedPixel(0x2a, 0) == 128 && protectedPixel(0x2a, 4) == 128);
    static_assert(protectedPixel(0x2a, 3) == 0 && protectedPixel(0x28, 3) == 0);
    u32 palette[256] = {};
    palette[0] = 0x00ffffff; // transparent white
    palette[1] = 0xff202020;
    palette[2] = 0xffff4000;
    palette[3] = 0x01ffffff;
    u32 data[2] = {};
    auto *p = reinterpret_cast<unsigned char *>(data);
    p[0] = 0x10;
    p[1] = 0x22; // padding
    p[2] = 0x30;
    assert(!luminous(data, palette, true, 2, 2, 4));
    p[2] = 0x20;
    assert(luminous(data, palette, true, 2, 2, 4));
    p[0] = 1;
    p[1] = 3;
    assert(!luminous(data, palette, false, 2, 1, 2));
    p[0] = 2;
    assert(luminous(data, palette, false, 2, 1, 2));
    assert(!luminous(palette, nullptr, false, 1, 1, 1));
    assert(!luminous(palette + 1, nullptr, false, 1, 1, 1));
    assert(luminous(palette + 2, nullptr, false, 1, 1, 1));
    assert(spriteAlpha(0x0150, 0, 1));
    assert(!spriteAlpha(0x0140, 0, 1));
    assert(spriteAlpha(0x0100, 1, 1));
    assert(!spriteAlpha(0x1050, 1, 16));
    assert(!spriteAlpha(0x0150, 0, 2));
    assert(!spriteAlpha(0x0150, 1, 0));
    assert(coefficient(0) == 0 && coefficient(8) == 128 && coefficient(31) == 255);
}
