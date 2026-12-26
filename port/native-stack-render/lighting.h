#pragma once

namespace Lighting {
// The list and details both fade BG3 and backdrop, with BG1/BG2
// changing during the page swap. BG0 and OBJ stay visible throughout.
// Stencil bit 7 protects foreground pixels. Bits 0-6 belong to DS windows.
constexpr bool dexFade(unsigned control) {
    unsigned targets = control & 63;
    // The detail screen manager overrides the page transition with
    // 0x2fef. Keep its moving 3D model and normal OBJ label visible.
    return control == 0x2fef || ((control & 128) && (targets & 0x39) == 0x28);
}
constexpr unsigned protectedPixel(unsigned control, unsigned layer) {
    if (control == 0x2fef && layer == 0)
        return 0x80;
    return control & (1u << layer) ? 0 : 0x80;
}

// Read only the original rectangle of the GE texture. Rows can include
// padding or a mirrored copy. Palette indices are already expanded to T4/T8.
inline bool luminous(const unsigned *pixels, const unsigned *palette, bool t4, unsigned w, unsigned h,
                     unsigned stride) {
    unsigned bright = 0, weight = 0;
    const auto *indices = reinterpret_cast<const unsigned char *>(pixels);
    for (unsigned y = 0; y < h; ++y) {
        for (unsigned x = 0; x < w; ++x) {
            unsigned i = y * stride + x;
            unsigned c;
            if (!palette)
                c = pixels[i];
            else if (t4)
                c = palette[(indices[i / 2] >> (4 * (i & 1))) & 15];
            else
                c = palette[indices[i]];
            unsigned a = c >> 24;
            weight += a;
            if ((c & 255) >= 224 || ((c >> 8) & 255) >= 224 || ((c >> 16) & 255) >= 224)
                bright += a;
        }
    }
    return weight && bright * 2 >= weight;
}

// Semi-transparent OBJ forces alpha blending. Ordinary OBJ requires
// explicit selection as a first target. OBJ cannot blend with itself.
inline bool spriteAlpha(unsigned control, unsigned mode, unsigned behind) {
    return ((control >> 8) & behind & 0x2f) && (mode == 1 || (mode == 0 && (control & 0xd0) == 0x50));
}

constexpr unsigned coefficient(unsigned n) {
    return n >= 16 ? 255 : (n * 255 + 8) / 16;
}
} // namespace Lighting
