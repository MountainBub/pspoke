#include <cassert>
#include <cmath>
#include "../../port/native-stack-render/lighting_cache.h"

int main() {
    const int identity[3][3] = {{4096, 0, 0}, {0, 4096, 0}, {0, 0, 4096}};
    int stretched[3][3] = {{65536, 0, 0}, {0, 4096, 0}, {0, 0, 4096}};
    int changed[3][3] = {{65536, 0, 0}, {0, 4000, 0}, {0, 0, 4096}};
    assert(!SameLightingTransform(stretched, changed));
    assert(!SameLightingTransform(changed, stretched));
    int collapsed[3][3] = {};
    assert(SameLightingTransform(collapsed, collapsed));
    collapsed[1][1] = 1;
    assert(!SameLightingTransform(collapsed, identity));
    int spun[3][3] = {{0, 65536, 0}, {-4096, 0, 0}, {0, 0, 4096}};
    assert(SameLightingTransform(stretched, spun));
    for (int frame = 0; frame <= 60; ++frame) {
        double angle = (42.0 - 20.0 * frame / 60) * std::acos(-1.0) / 180;
        int c = std::lround(4096 * std::cos(angle)), s = std::lround(4096 * std::sin(angle));
        int tilt[3][3] = {{4096, 0, 0}, {0, c, s}, {0, -s, c}};
        assert(SameLightingTransform(identity, tilt));
        // At model scale 16 even one fixed-point rounding step can exceed
        // the old absolute tolerance. Changes to model scale still matter.
        int scaled[3][3] = {}, rotated[3][3] = {};
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j) {
                scaled[i][j] = identity[i][j] * 16;
                rotated[i][j] = tilt[i][j] * 16;
            }
        rotated[0][0]++;
        assert(SameLightingTransform(scaled, rotated));
        rotated[0][0] += 4096;
        assert(!SameLightingTransform(scaled, rotated));
        tilt[0][1] = 128;
        assert(!SameLightingTransform(identity, tilt));
        tilt[0][1] = 0;
        tilt[0][0] = 4000;
        assert(!SameLightingTransform(identity, tilt));
    }
}
