#pragma once
#include <initializer_list>
// Screen-space control guide. Keep the DS image intact, including sliding
// character pages, the nickname prompt and the moving selection outline.
namespace NamingGuide {
constexpr int width = 362, inset = (480 - width) / 2;
struct Vertex {
    unsigned color;
    short x, y, z;
};
constexpr int capacity = 1024;
struct Guide {
    Vertex v[capacity];
    int count;
    static constexpr unsigned ink = 0xff603c35, edge = 0xffbd5252, paper = 0xffe6f6f6;
    void rect(int x, int y, int w, int h, unsigned c) {
        if (count + 2 > capacity)
            return;
        v[count++] = {c, (short)x, (short)y, 0};
        v[count++] = {c, (short)(x + w), (short)(y + h), 0};
    }
    void label(int center, int y, const char *s, unsigned c) {
        // Five octal digits per glyph, one three-bit row per digit.
        static const unsigned short font[] = {025755, 065656, 074447, 065556, 074647, 074644, 074557,
                                              055755, 072227, 011157, 055655, 044447, 057755, 057775,
                                              075557, 075744, 075571, 075765, 074717, 072222, 055557,
                                              055552, 055775, 055255, 055222, 071247};
        int n = 0;
        while (s[n])
            ++n;
        int x = center - 4 * n + 1;
        for (; *s; ++s, x += 8) {
            if (*s == ' ')
                continue;
            unsigned glyph = font[*s - 'A'];
            for (int row = 0; row < 5; row++) {
                int mask = (glyph >> (12 - 3 * row)) & 7;
                for (int col = 0; col < 3; col++)
                    if (mask & (4 >> col))
                        rect(x + col * 2, y + row * 2, 2, 2, c);
            }
        }
    }
    void pill(int x, int y, const char *name, const char *action) {
        rect(x - 26, y - 7, 52, 16, ink);
        rect(x - 24, y - 9, 48, 20, ink);
        label(x, y - 5, name, paper);
        label(x, y + 17, action, ink);
    }
    void build(bool touch) {
        count = 0;
        constexpr int l = inset / 2, r = 480 - inset + l;
        for (int c : {l, r}) {
            rect(c - 29, 0, 59, 272, edge);
            rect(c - 27, 0, 55, 272, 0xffd5b4ac);
            rect(c - 26, 2, 53, 268, 0xffefdeda);
            for (int y : {12, 257})
                for (int x = -8; x <= 8; x += 8)
                    rect(c + x - 1, y, 3, 3, 0xffbd8b7b);
        }
        rect(l - 5, 39, 10, 30, ink);
        rect(l - 15, 49, 30, 10, ink);
        rect(l - 2, 52, 4, 4, 0xffbd8b7b);
        label(l, 77, "MOVE", ink);
        pill(l, 131, "SELECT", "PAGE");
        pill(l, 207, "START", "TO OK");
        for (int y : {85, 173}) {
            rect(r - 16, y - 9, 32, 18, ink);
            rect(r - 13, y - 13, 26, 26, ink);
            rect(r - 9, y - 16, 18, 32, ink);
        }
        for (int i = -10; i <= 10; i++) {
            int a = i < 0 ? -i : i;
            int x = a <= 3 ? 10 : a <= 5 ? 9 : a <= 7 ? 8 : a == 8 ? 7 : a == 9 ? 5 : 3;
            unsigned red = 0xff8378ff;
            if (a >= 9)
                rect(r - x, 85 + i, 2 * x + 1, 1, red);
            else {
                rect(r - x, 85 + i, 3, 1, red);
                rect(r + x - 2, 85 + i, 3, 1, red);
            }
            if (a <= 8) {
                rect(r + i - 1, 173 + i - 1, 3, 3, 0xffffc388);
                rect(r - i - 1, 173 + i - 1, 3, 3, 0xffffc388);
            }
        }
        label(r, 109, touch ? "TAP" : "ENTER", ink);
        label(r, 197, "ERASE", ink);
    }
};
} // namespace NamingGuide
