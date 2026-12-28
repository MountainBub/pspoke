// The GE takes at most 512 texels per axis. Check every output channel
// against a full source image, including both ends of the longest row.
#include <cassert>
#include <cstring>
#include <vector>
#include "../../port/native-stack-render/texture_reduction.h"

static void check(unsigned w, unsigned h) {
    using namespace TextureReduction;
    assert(shift(w, h) == 1);
    std::vector<unsigned char> source(w * h * 4), gpu(w * h);
    for (unsigned i = 0; i < source.size(); ++i)
        source[i] = (i * 67 + (i / (4 * w)) * 89 + i / 7) & 255;
    unsigned calls = 0;
    halfRGBA(gpu.data(), w, h, [&](unsigned y, unsigned char *row) {
        assert(y == calls && y < h);
        ++calls;
        std::memcpy(row, &source[y * w * 4], w * 4);
    });
    assert(calls == h);
    for (unsigned y = 0; y < h / 2; ++y)
        for (unsigned x = 0; x < w / 2; ++x)
            for (unsigned c = 0; c < 4; ++c) {
                unsigned sum = 0;
                for (unsigned dy = 0; dy < 2; ++dy)
                    for (unsigned dx = 0; dx < 2; ++dx)
                        sum += source[((2 * y + dy) * w + 2 * x + dx) * 4 + c];
                assert(gpu[(y * (w / 2) + x) * 4 + c] == (sum + 2) / 4);
            }
}
int main() {
    static_assert(TextureReduction::shift(512, 512) == 0);
    static_assert(TextureReduction::shift(8, 8) == 0);
    check(1024, 512);
    check(8, 1024);
    check(1024, 8);
    check(1024, 1024);
}
