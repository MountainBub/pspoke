#pragma once
namespace DisplayCapture {
// Engine A displays the prior VRAM C image while capturing the next one.
// Only full-size composed A+B with zero offsets supports the opaque GE path.
constexpr bool supportsBlend(unsigned display, unsigned capture, unsigned banks) {
    constexpr unsigned mode = (1u << 31) | (2u << 29) | (3u << 20) | (2u << 16);
    return (capture & ~0x1f1fu) == mode && (capture & 31) <= 16 && ((capture >> 8) & 31) <= 16 &&
           (banks & 4) && (display & 0xf008fu) == 0xa0008u;
}

// Two RGB5551 frames share the adapter's unused overlay space.
template <unsigned Offset>
struct History {
    static constexpr unsigned bytes = 256 * 192 * 2;
    static constexpr unsigned base = Offset;
    static_assert(base + 2 * bytes <= 0x200000);
    unsigned index = 0;
    bool valid = false;
    unsigned pages[bytes / 4096] = {};

    unsigned previous() const { return base + index * bytes; }
    unsigned next() const { return base + (index ^ 1u) * bytes; }
    void advance() { index ^= 1u; }
    // A new capture seed or a clear supersedes the old image.
    void observe(const unsigned *bank) {
        for (unsigned i = 0; i < bytes / 4096; ++i) {
            if (pages[i] != bank[i])
                valid = false;
            pages[i] = bank[i];
        }
    }
};

} // namespace DisplayCapture
