#include <cassert>
#include "../../port/native-stack-render/display_capture.h"

int main() {
    using DisplayCapture::supportsBlend;
    constexpr unsigned display = 0xa0108, mode = 0xc0320000;
    for (unsigned a = 0; a < 32; a++)
        for (unsigned b = 0; b < 32; b++)
            assert(supportsBlend(display, mode | (b << 8) | a, 4) == (a <= 16 && b <= 16));
    for (unsigned bit = 0; bit < 32; bit++)
        if (!((1u << bit) & 0x1f1fu))
            assert(!supportsBlend(display, mode ^ (1u << bit), 4));
    assert(!supportsBlend(display, mode, 3));
    assert(!supportsBlend(0x10108, mode, 4));

    DisplayCapture::History<0x180000> history;
    unsigned pages[history.bytes / 4096] = {};
    for (auto &page : pages) {
        history.valid = true;
        history.observe(pages);
        assert(history.valid);
        page++;
        history.observe(pages);
        assert(!history.valid);
    }
}
