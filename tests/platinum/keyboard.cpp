#include "../../port/native-stack-render/keyboard.h"
#include <cassert>
#include <cstdio>
int main(int argc, char **) {
    using namespace NamingGuide;
    static unsigned out[272][480];
    static_assert(width + 2 * inset == 480 && width * 192 - 272 * 256 < 192 && 272 * 256 - width * 192 < 192);
    for (bool touch : {true, false}) {
        Guide g{};
        g.build(touch);
        assert(g.count > 0 && g.count < capacity && !(g.count % 2));
        for (int i = 0; i < g.count; i += 2) {
            auto a = g.v[i], b = g.v[i + 1];
            assert(0 <= a.x && a.x < b.x && b.x <= 480);
            assert(0 <= a.y && a.y < b.y && b.y <= 272);
            assert(b.x <= inset || a.x >= 480 - inset);
            for (int y = a.y; y < b.y; y++)
                for (int x = a.x; x < b.x; x++)
                    out[y][x] = a.color;
        }
        for (auto &row : out)
            for (int x = 0; x < 480; x++)
                assert(bool(row[x]) == (x < inset || x >= 480 - inset));
    }
    if (argc > 1)
        fwrite(out, 1, sizeof(out), stdout);
}
