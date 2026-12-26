// SPDX-License-Identifier: GPL-3.0
#pragma once

namespace WeatherSprites {
// The field effects manager owns BG2 for both repeating weather textures
// and the screen-centred darkness aperture. Track ownership independently
// of blend registers: wind/ash overlays can be entirely unblended.
struct Background {
    const void *owner = nullptr;
    unsigned resource = 0xffff;
    void begin(const void *effect, unsigned id) {
        owner = effect;
        resource = id;
    }
    void end(const void *effect) {
        if (owner == effect)
            clear();
    }
    void clear() {
        owner = nullptr;
        resource = 0xffff;
    }
    bool tiled() const {
        return owner && resource < 11 && resource != 7;
    }
    bool aperture() const {
        return owner && resource == 7;
    }
};

// Extend the scrolling map either side of its original centre, retaining
// a one-to-one tile sampling grid (rather than scaling/repeating an edge).
constexpr unsigned backgroundOrigin(int width) {
    return (512 - (width - 256) / 2) & 511;
}

// Carry the sprite's original anchor alongside its OAM cells. This keeps
// multi-cell and affine particles together when their positions are widened.
// The real OAM remains untouched for dual-screen and software composition.
struct Cell {
    int anchor = 0;
    bool weather = false;
};

struct Registry {
    Cell pending[128]{}, visible[128]{};
    bool recording = false;
    int anchor = 0;

    void mark(unsigned index) {
        if (index < 128)
            pending[index] = {anchor, recording};
    }
    void publish() {
        for (unsigned i = 0; i < 128; ++i) {
            visible[i] = pending[i];
            pending[i] = {};
        }
    }
    void clear() {
        *this = {};
    }
    bool contains(unsigned index) const {
        return index < 128 && visible[index].weather;
    }
    bool any() const {
        for (const auto &cell : visible)
            if (cell.weather)
                return true;
        return false;
    }
};

// OAM stores X modulo 512. Unwrap it relative to the source sprite anchor,
// spread the anchor across the new viewport, then retain the cell offset.
// In particular, do not stretch each individual snowflake or rain sprite.
constexpr int position(int encodedX, int anchor, int width) {
    const int relative = ((encodedX - anchor + 256) & 511) - 256;
    const int scaled = (anchor * width + (anchor >= 0 ? 128 : -128)) / 256;
    return scaled + relative;
}
} // namespace WeatherSprites
