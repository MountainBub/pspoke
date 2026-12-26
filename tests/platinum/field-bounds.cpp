#include <cassert>
#include <random>
#include "../../port/native-stack-render/g3_vtx.h"
#include "../../port/native-stack-render/field_bounds.h"

int main() {
    GuVertex vertices[96]{};
    for (auto &v : vertices)
        v.x = 2;
    float identity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    FieldBounds box{};
    unsigned budget = 48;
    box.extend(vertices, 96, budget);
    assert(!budget && box.scanned == 48);
    budget = 48;
    box.extend(vertices, 96, budget);
    assert(box.scanned == 96 && box.outside(identity));
    identity[12] = -1;
    assert(!box.outside(identity));

    // Compare rejection against a brute-force test of all vertices.
    std::mt19937 rng(132);
    std::uniform_real_distribution<float> value(-2, 2);
    int rejected = 0;
    for (int trial = 0; trial < 20000; trial++) {
        float m[16];
        for (auto &f : m)
            f = value(rng);
        float x = value(rng), y = value(rng), z = value(rng);
        for (auto &v : vertices) {
            v.x = x + value(rng) * .2f;
            v.y = y + value(rng) * .2f;
            v.z = z + value(rng) * .2f;
        }
        box.scanned = 0;
        budget = 96;
        box.extend(vertices, 96, budget);
        if (!box.outside(m))
            continue;
        ++rejected;
        unsigned common = 15;
        for (auto &v : vertices) {
            auto clip = [&](int i) { return m[i] * v.x + m[i + 4] * v.y + m[i + 8] * v.z + m[i + 12]; };
            float w = clip(3);
            common &= (clip(0) < -w) | ((clip(0) > w) << 1) | ((clip(1) < -w) << 2) | ((clip(1) > w) << 3);
        }
        assert(common);
    }
    assert(rejected > 1000);
}
