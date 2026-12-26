// Host regression for the widescreen weather compositor:
// g++ -std=c++17 tests/platinum/weather-sprites.cpp -o /tmp/weather-test && /tmp/weather-test
#include <cassert>
#include <initializer_list>
#include "../../port/native-stack-render/weather-sprites.h"

using namespace WeatherSprites;

int main() {
    Background bg;
    int first = 0, second = 0;
    assert(!bg.tiled() && !bg.aperture());
    for (unsigned resource = 0; resource < 11; ++resource) {
        bg.begin(&first, resource);
        assert(bg.tiled() == (resource != 7));
        assert(bg.aperture() == (resource == 7));
    }
    bg.begin(&second, 0);
    bg.end(&first); // an old effect must not clear a newly started effect
    assert(bg.tiled());
    bg.end(&second);
    assert(!bg.tiled());
    bg.begin(&first, 7);
    bg.clear();
    assert(!bg.aperture());
    for (int width : {256, 340, 384}) {
        const unsigned origin = backgroundOrigin(width);
        const unsigned margin = (width - 256) / 2;
        assert(((origin + margin) & 511) == 0);
        assert(((origin + margin + 255) & 511) == 255);
        for (unsigned x = 1; x < (unsigned)width; ++x)
            assert(((origin + x) & 511) == (((origin + x - 1) & 511) + 1) % 512);
    }
    Registry sprites;
    sprites.mark(4); // Normal UI is not weather.
    sprites.recording = true;
    sprites.anchor = 8;
    sprites.mark(5);
    sprites.mark(6); // Two cells of the same particle.
    sprites.recording = false;
    sprites.mark(7);
    sprites.mark(128);      // Reject out-of-range slots.
    assert(!sprites.any()); // Not yet copied to hardware OAM.
    sprites.publish();
    assert(sprites.any() && !sprites.contains(4) && !sprites.contains(7));
    assert(sprites.contains(5) && sprites.contains(6) && !sprites.contains(128));
    assert(sprites.visible[5].anchor == 8 && sprites.visible[6].anchor == 8);

    // All field scaling modes expand the particle positions across the
    // whole viewport, and retain the local size of each particle cell.
    for (int width : {256, 340, 384}) {
        assert(position(0, 0, width) == 0);
        assert(position(128, 128, width) == width / 2);
        assert(position(255, 255, width) == (255 * width + 128) / 256);
        assert(position(256, 256, width) == width);
        for (int anchor : {-64, -1, 0, 8, 128, 254, 256, 319}) {
            for (int offset : {-32, -8, 0, 8, 32}) {
                int encoded = (anchor + offset) & 511;
                assert(position(encoded, anchor, width) == position(anchor & 511, anchor, width) + offset);
                if (width == 256)
                    assert(position(encoded, anchor, width) == anchor + offset);
            }
        }
        if (width > 256) {
            assert(position(8, 8, width) < (width - 256) / 2);
            assert(position(248, 248, width) > (width + 256) / 2);
        }
    }

    // Tags change with the OAM transfer, not with the next game frame.
    // A UI sprite taking a weather slot must not inherit its tag.
    sprites.mark(5);
    assert(sprites.contains(5));
    sprites.publish();
    assert(!sprites.any());
    sprites.recording = true;
    sprites.mark(127);
    sprites.publish();
    assert(sprites.contains(127));
    sprites.clear();
    assert(!sprites.any() && !sprites.recording);
    sprites.publish();
    assert(!sprites.any());
}
