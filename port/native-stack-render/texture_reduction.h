#pragma once

// DS dimensions are powers of two up to 1024. Halve both axes together
// for the GE's 512 limit, preserving aspect ratio and normalized UVs.
namespace TextureReduction {
constexpr unsigned shift(unsigned width, unsigned height) {
    return width > 512 || height > 512;
}

// Caller validates the DS dimensions and VRAM footprint. Decode only two
// rows at once so GeoNet never needs a contiguous 2 MiB temporary image.
template <typename DecodeRow>
void halfRGBA(unsigned char *out, unsigned width, unsigned height, DecodeRow decode) {
    alignas(16) static unsigned char rows[2][1024 * 4];
    for (unsigned y = 0; y < height; y += 2) {
        decode(y, rows[0]);
        decode(y + 1, rows[1]);
        for (unsigned x = 0; x < width * 4; x += 8) {
            for (unsigned c = x; c < x + 4; ++c) {
                unsigned sum = rows[0][c] + rows[0][c + 4] + rows[1][c] + rows[1][c + 4];
                *out++ = (sum + 2) / 4;
            }
        }
    }
}
} // namespace TextureReduction
