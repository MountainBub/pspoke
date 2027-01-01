# Adding a PSP renderer adapter

Both games compile the same renderer in `port/native-stack-render`. The SoulSilver
wrapper in `port/soulsilver-native-assets/renderer` shows how to supply
game-specific window handling and link the resulting library.

## Build and profiling

Set `INCDIR` and `RENDER_DEFINES` before including `renderer.mk`. The shared
fragment owns the release flags, texture tracking and the sampled developer
profile. With `DEV=1 G3_HWPROF=1`, provide `PSPNativeMemLog` and look for `[G3HW]` in the
card log. Compare identical replays and layouts on the same hardware. The
profile samples work and adds overhead, so measure final frame times in release.

After building both games, check the staged renderer with the decoder, display-list
cache and texture verification flags enabled. Use the same PSP toolchain as the build.

```sh
export PSPDEV="${PSPDEV:-$PWD/.cache/pspdev}"
export PATH="$PSPDEV/bin:$PATH"
make -C .work/tree/test_out/native-stack-render DEV=1 check-renderer
make -C .work/tree/test_out/soulsilver-native-assets/renderer DEV=1 check-renderer
```

These checks compile without linking or changing release objects. Rebuild after
source edits to refresh the staged files. Replays still need a verification build
to compare the optimized paths against their reference implementations.

## Field rendering

Call `PSPNativeFieldGeometry(1)` immediately before synchronous map submission
and `PSPNativeFieldGeometry(0)` after the final field draw. Keep early returns,
skipped passes and task scheduling outside that pair. This allows geometry
reuse and conservative bounds rejection at the original DS aspect ratio.
The renderer tests the matrix actually submitted to the GE. Widescreen
projection and HUD layout remain the game's responsibility.

## Texture writes

Link `vram_dirty.o` and call `PSPNativeVramDirty` for writes to the native
LCDC backing store, including DMA, clears, translated stores and software
capture. Resolve DS addresses first. The two SoulSilver translators embed
`port/shared/translated_memory.h` for unaligned byte, halfword and word stores.
The map translator instruments functions that load LCDC addresses directly.
Keep `PSPOKE_DIRECT_VRAM_STORES` enabled when native or translated code may
bypass the hooks. It forces snapshot validation on first use after a GE fence.
When adding a port without write hooks, disable the texture shortcut with
`OPT_TEX=`. Use `RENDER_EXTRA=-DOPT_TEX_VERIFY` to compare skipped hits
against the source bytes during replay.

## Oversized textures

The GE accepts at most 512 texels on each axis. For a larger DS texture
such as the 1024 × 512 GeoNet globe, validate and snapshot the original
VRAM range. Reduce both dimensions by half for upload. The cache key
and normalized coordinates use the original dimensions. Through-mode
coordinates and pixel scans use the reduced dimensions. Mirrored repeat
falls back to ordinary repeat for these images.

The reducer uses two shared rows (8 KiB) on the render thread. Keep its
calls serialized. The cache budget includes the upload and source snapshot.

## Display capture

`display_capture.h` checks the DS display and capture registers and owns
the double-buffer history. Its template argument is an unused EDRAM offset
for two 256 × 192 RGB5551 frames. The adapter must also check that the game
uses the result for display and that the layout leaves the memory available.
Platinum supplies a one-frame scene marker and fixed blend coefficients.
SoulSilver permits variable coefficients and excludes HBlank window rows
before selecting this path. Add a game policy in `capture_adapter.h` before
enabling hardware feedback for another game. Preserve the game's existing
fallback when a capture is ineligible.

Run `bash tests/host.sh` for register, cache, layout and write-tracking checks.
See `tests/README.md` for the PSP loader and PPSSPP replay tests.
