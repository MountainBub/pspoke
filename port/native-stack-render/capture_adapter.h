#pragma once
// Restrict the hardware path to cases where the game consumes the previous
// image as a display surface. Other VRAM consumers require software capture.
namespace CaptureAdapter {
#ifdef PSPOKE_SOULSILVER
// Overlays 106 and 116 select their own blend coefficients.
inline bool accepts(unsigned, bool) { return true; }
inline bool layoutAllowsCapture() { return true; }
#else
inline bool accepts(unsigned capture, bool marked) {
    return marked && (capture & 0x1f1fu) == 0x0c04u;
}
inline bool layoutAllowsCapture() { return FullDex::Canvas::currentScene() == FullDex::Pair; }
#endif
} // namespace CaptureAdapter
