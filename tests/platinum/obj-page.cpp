#include "../../port/native-stack-render/obj-page.h"
#include <cassert>
#include <array>

int main() {
    std::array<uint8_t, 262144> vram;
    for (unsigned i = 0; i < vram.size(); ++i)
        vram[i] = (i * 17u) ^ (i >> 8) ^ (i >> 15);
    // Independent reference using direct coordinates, including negative
    // source positions, VRAM wrapping and both nibbles of 4-bit tiles.
    for (int w : {16, 32})
        for (bool eight : {false, true})
            for (unsigned start : {10u, 1022u, 8190u}) {
                for (int a : {-256, -181, 0, 181, 256})
                    for (int b : {-256, -181, 0, 181, 256}) {
                        std::array<uint8_t, 4096> out;
                        out.fill(255);
                        ObjPage::rotateBall(out.data(), vram.data(), vram.size() - 1, start, w, eight, a, b,
                                            -b, a);
                        for (int y = -w; y < w; y++)
                            for (int x = -w; x < w; x++) {
                                int u = w * 128 + x * a + y * b, v = w * 128 - x * b + y * a;
                                int expected = 0;
                                if (u >= 0 && v >= 0 && u < w * 256 && v < w * 256) {
                                    unsigned col = u / 256, row = v / 256;
                                    unsigned bit = start * 256 + ((row / 8) * w * 8 + (col / 8) * 64 +
                                                                  row % 8 * 8 + col % 8) *
                                                                     (eight ? 8 : 4);
                                    expected =
                                        (vram[bit / 8 % vram.size()] >> (bit % 8)) & (eight ? 255 : 15);
                                }
                                assert(out[(y + w) * 2 * w + x + w] == expected);
                            }
                    }
            }
    // Jubilife: Dawn at tile 1002, Lucas at 1202.
    assert(ObjPage::crosses64(501 * 2));
    assert(!ObjPage::crosses64(601 * 2));
    assert(!ObjPage::crosses64(960));
    assert(ObjPage::crosses64(961));
    for (unsigned start = 0; start < vram.size() / 32; ++start) {
        if (!ObjPage::crosses64(start))
            continue;
        std::array<uint8_t, 2048> image;
        ObjPage::pack64(image.data(), vram.data(), vram.size() - 1, start);
        for (unsigned y = 0; y < 64; ++y)
            for (unsigned x = 0; x < 64; ++x) {
                unsigned source =
                    (start * 64 + (y / 8) * 512 + (x / 8) * 64 + (y % 8) * 8 + x % 8) % (vram.size() * 2);
                unsigned expected = (vram[source / 2] >> (4 * (source % 2))) & 15;
                assert(((image[y * 32 + x / 2] >> (4 * (x % 2))) & 15) == expected);
            }
    }
    for (unsigned shift = 0; shift < 4; ++shift) {
        std::array<uint8_t, 8192> ball;
        ObjPage::packTrainerBall(ball.data(), vram.data(), vram.size() - 1, shift);
        for (unsigned y = 0; y < 128; y++)
            for (unsigned x = 0; x < 64; x++) {
                unsigned cell = (y < 64 ? 2 : 0) + (x >= 32);
                unsigned tile = (cell * 64 << shift) + (y % 64 / 8) * 8 + x % 32 / 4;
                assert(ball[y * 64 + x] == vram[tile * 32 + y % 8 * 4 + x % 4]);
            }
    }
}
