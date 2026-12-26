#pragma once
#include <stdint.h>
#include <string.h>

namespace ObjPage {
// DS 1D mapping specifies the starting address in units of 32..256
// bytes. Each 4-bit tile occupies 32 bytes regardless of that unit.
inline bool crosses64(unsigned firstTile) {
    return (firstTile & 1023u) > 1024u - 64u;
}
inline void pack64(uint8_t *out, const uint8_t *vram, unsigned mask, unsigned firstTile) {
    for (unsigned tile = 0; tile < 64; ++tile) {
        const uint8_t *src = vram + (((firstTile + tile) * 32) & mask);
        uint8_t *dst = out + (tile / 8) * 256 + (tile % 8) * 4;
        for (unsigned y = 0; y < 8; ++y)
            memcpy(dst + y * 32, src + y * 4, 4);
    }
}
// Double-size square OBJ. Sample the DS inverse matrix at integer pixel
// positions, keeping the original 8.8 precision across tile boundaries.
inline void rotateBall(uint8_t *out, const uint8_t *vram, unsigned mask, unsigned firstTile, int size,
                       bool eightBit, int a, int b, int c, int d) {
    unsigned base = (eightBit ? (firstTile & ~1u) : firstTile) * 32;
    for (int y = -size; y < size; ++y) {
        int u = size * 128 - size * a + y * b, v = size * 128 - size * c + y * d;
        for (int x = -size; x < size; ++x, u += a, v += c) {
            unsigned sx = unsigned(u) >> 8, sy = unsigned(v) >> 8;
            uint8_t index = 0;
            if (sx < unsigned(size) && sy < unsigned(size)) {
                unsigned pixel = ((sy / 8) * (size / 8) + sx / 8) * 64 + (sy % 8) * 8 + sx % 8;
                index = eightBit ? vram[(base + pixel) & mask]
                                 : (vram[(base + pixel / 2) & mask] >> ((pixel & 1) * 4)) & 15;
            }
            *out++ = index;
        }
    }
}
// The trainer cell stores bottom left/right before top left/right.
inline void packTrainerBall(uint8_t *out, const uint8_t *vram, unsigned mask, unsigned shift) {
    for (unsigned q = 0; q < 4; q++) {
        unsigned first = (q ^ 2u) * 64u << shift;
        for (unsigned tile = 0; tile < 64; tile++) {
            const uint8_t *src = vram + (((first + tile) * 32) & mask);
            uint8_t *dst = out + (q / 2) * 4096 + (q % 2) * 32 + (tile / 8) * 512 + (tile % 8) * 4;
            for (unsigned row = 0; row < 8; row++)
                memcpy(dst + row * 64, src + row * 4, 4);
        }
    }
}
} // namespace ObjPage
