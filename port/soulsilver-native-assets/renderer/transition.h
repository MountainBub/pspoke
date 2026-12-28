#pragma once

// Overlay 115 captures the field once, then remaps VRAM C as a direct
// colour BG3. Overlay 106 instead displays VRAM directly (feedback blur).
struct SSTransition {
    unsigned armedAt = 0;
    bool pending = false, visible = false;

    bool update(unsigned frame, unsigned display, unsigned capture, unsigned bankC,
                unsigned bg3, bool identity) {
        if (capture == 0xc0320c04 && (display & 0x30f08) == 0x10108 && (bankC & 0x87) == 0x80) {
            armedAt = frame;
            pending = true;
            visible = false;
            return true;
        }
        const bool bitmap = (display & 0x30807) == 0x10803 && (bg3 & 0xffbf) == 0x4887 &&
                            (bankC & 0x9f) == 0x89 && identity;
        if ((capture & 0x80000000) || frame - armedAt > 16)
            pending = false;
        visible = bitmap && (pending || visible) && !(capture & 0x80000000);
        if (visible)
            pending = false;
        return false;
    }
};
