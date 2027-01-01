# Developing pspoke

## Layout

| Path | What it is |
|---|---|
| `build.sh` | Entry point: ROM check, then `scripts/<game>.sh`. |
| `scripts/` | Build steps (`fetch.sh`, `stage.sh`, `platinum.sh`, ...), `prereqs.sh` (checks git/python3/make/patch/rsync/curl/tar and offers to install what is missing; `PSPPOKE_ASSUME_YES=1` skips the prompt), `install.sh`, `check_native_pbp.py` (PSP loader limits). |
| `port/` | PSP runtime and build tools. Staging places components from `port/probes/` alongside the other components in `test_out/`. |
| `patches/` | Patches applied to the downloaded decompilations and to generated per-overlay source copies. |
| [docs/RENDERER.md](RENDERER.md) | Shared renderer flags, field geometry, VRAM write tracking and display capture for each port. |
| `docs/QOL.md` | Every quality-of-life change, per Pokémon/item, and its build flag. |
| `docs/INSTALL.md` | Prerequisites and per-platform install notes (macOS, Linux, Windows/WSL). |
| `tests/` | Regression suite (`run.sh`), synthetic save fixtures, `tests/README.md`. |
| `third_party/melonDS/` | The four melonDS headers the renderer includes (GPL-3.0). |
| `.cache/upstream/` | Downloaded pinned sources (created by the build). |
| `.work/tree/` | The staged build tree shared by both games (created by the build; safe to delete). |
| `dist/` | Built EBOOTs. |

Main components in `port/` (Platinum):

- `probes/native-core-proof/` rebuilds the trainer AI.

- `native-audio-app/`: the PSP program. `main.c` (boot, ROM and save paths), `frame.c` (frame loop, pacing, DEV logging),
  `input.c`, `osk.c`/`naming_osk.c` (PSP on-screen keyboard for name entry), `platform.c`, `services/` (file system from
  the ROM, DMA, locks, power). `overlays/` turns the game's DS overlays into native modules (`generate.py`, `build.py`,
  `internal.py`, `gen-link.py`). `sdk-g3stack/` holds patched SDK sources (immediate 3D commands without malloc).
- `native-stack-render/`: the DS 3D-to-PSP-GPU renderer (display-list cache, fixed-point fast paths, pipelined present,
  texture change detection from VRAM writes: `native-audio-app/vram_dirty.c` + `opttex_redirect.py`).
- `native-render-opt/`: melonDS-derived 2D engine (`GPU2D_Soft.cpp`, `native_gpu.cpp`).
- `probes/native-probe/`: header generators, register/memory backing, network/internal library compile scripts, particle fix.
- `native-audio-sound/`, `probes/native-audio-probe/`: DS sound engine; `sas_out.c` uses software PCM by default on Platinum.
  Set `audio=sas` to use the PSP sceSasCore voice mixer.
- Small services: `native-threads`, `native-alarms`, `native-offline`, `native-sdl-thread`, `native-cadence`,
  `probes/native-memory-probe`, `probes/native-backup-probe` (save file), `probes/native-sdk-probe` (SDK compile).

SoulSilver components in `port/` (it reuses the SDK, services and renderer core above):

- `soulsilver-native-core/`: `prepare.py`/`finish_headers.py`/`final_compat.py` make a compilable copy of the
  pokeheartgold-slop sources (then `patches/soulsilver/*.patch` apply pspoke's game changes); `crossprobe.py` +
  `archive.py` compile all 529 game files. `nitromain-perf/` is the PSP program (`main.c`, `frame.c`, `input.c`,
  `osk.c`, native ports of hot functions, `linkfile.prx` with the `.native.backing` split for the 32 MiB loader limit).
- `soulsilver-native-overlays/build_registry.py`: splits game/data objects per DS overlay using your ROM's overlay table.
- `soulsilver-native-data/`: converts the decompilation's assembly data to PSP objects (`python/` bundles ndspy).
- `soulsilver-native-codegen/`, `soulsilver-native-play/maploader/`: translate not-yet-decompiled ARM assembly from the
  decompilation into C (`library.py`, `port.py`; seeds and ABI notes in the JSON files).
- Smaller native ports: `soulsilver-native-{player-movement,menu-sprites,window,sound-helpers,islands,particles,billboards}`,
  `soulsilver-native-assets/fade-port` (screen wipes) and `renderer` (SoulSilver renderer variant).
- `native-sound-audio/`: SoulSilver's sound backend (same sceSasCore output, `sas_out.c`).

Folder names are historical (each started as an isolated proof); build scripts rely on this relative layout.

## Dev vs normal builds

See the [build configuration contract](BUILD_FLAGS.md) for defaults, supported combinations,
test-only inputs and conflicting linker hooks.

`./build.sh <game> --rom ... --dev` passes `DEV=1` to the renderer and app Makefiles:

- `PSP_NATIVE_DEV`: on-screen counter (`NATIVE xx.x fps game/audio/render ms`), per-30-frame timing collection,
  `[FPS]`/`[PERF]`/`[GEASYNC]` lines in `native-memlog.txt` every 600 frames.
- `PSP_NATIVE_GAME_PROF`: `[GPROF]` game-thread buckets and allocator counters (adds link-time wraps). Platinum
  only: the SoulSilver Makefile has no `GAME_PROF`.
- `PSP_NATIVE_G3_HWPROF` enables sampled `[G3HW]` 3D timing. Platinum enables it by default in dev builds.
  For SoulSilver, use `G3_HWPROF=1 ./build.sh soulsilver --rom "/path/to/SoulSilver.nds" --dev`.
  Timing individual commands can slow the animated title on hardware.

Normal builds define none of these; error and startup lines are still logged. Use `#ifdef PSP_NATIVE_DEV` for any new
debug output. printf is invisible on real hardware, so log through `PSPNativeMemLog`.

## Iterating

Edit sources in `port/` and decompilation patches in `patches/`. The build fingerprints sources,
build scripts (excluding the installer), patches, bundled dependencies, the lockfile and tool paths before reusing phase stamps.
A change restages both games on the next build. Unchanged inputs reuse the expensive compilation phases.
Keep edits out of `.work/tree/` because restaging replaces that generated directory.
Run `./build.sh clean` after replacing a compiler in place.

## Tests

`tests/run.sh` builds each game, runs the loader audit and, with `PPSSPP_HEADLESS` set, replays recorded scenarios
(menus, battles, evolutions, the QoL features) in headless PPSSPP and checks the game's log. Run it before a pull
request; `tests/README.md` explains the scenarios, fixtures and how to add one.

Other checks:
- `python3 scripts/check_native_pbp.py dist/.../EBOOT.PBP`: the retail PSP loader rejects EBOOTs with a section ending
  past 32 MiB (error 80020148). Every build runs this; PPSSPP does not enforce it.
- Diagnostic make variables (test links only, never in `./build.sh` output): Platinum `WARP_TO=<map>,<x>,<z>`
  (`diag_warp.c`) and `QOL_TEST`; SoulSilver `WARP_TO`, `NO_WILD`, `GIVE_SPECIES`, `REPEL_STEPS`, ... (see its
  Makefile). `tests/run.sh` uses them to set scenes up.
- One-off emulator runs: `run_probe.py` in `port/native-audio-app/` and `port/soulsilver-native-core/nitromain-perf/`
  stage a throwaway memory stick and run the EBOOT (`--ppsspp`, `--rom`, `--save`/`--fixture`, `--seconds`;
  SoulSilver also takes `--input-script` and `--frames`). Emulator timings say nothing about PSP speed.

## Rules for contributions

- Never commit ROMs, saves, extracted game data, compiled objects or EBOOTs (`.gitignore` covers them).
- Decompilation changes go in `patches/`, not as copied source files.
- Keep melonDS/libntr license headers in derived files.

## Adding game support

Only Platinum and SoulSilver currently build. For another cartridge, start by identifying which code
can be shared with a working game and which parts depend on the ROM revision.

- Define the verified cartridge name, identifier and SHA1 in `game_info` in `scripts/common.sh`.
  The build, installer and regression runner use the same entry. Keep the PSP folder and save names
  distinct for each game, even when two versions use the same engine.
- Reuse the PSP renderer, input, sound and SDK services where they match the game's requirements.
  Keep ROM extraction, overlay tables, patches and scene rules with the game or engine that owns them.
  Diamond and Pearl can start with a comparison against Platinum, and HeartGold against SoulSilver.
  Check the Gen V engine separately before sharing Black/White or Black 2/White 2 code.
- Add a build command in `scripts/<game>.sh`. Stage sources through `phase_base`, then use
  `finish_build` for the loader check, EBOOT and configuration. Include the game's outputs in
  `build.sh clean` and add a boot test before listing it as supported.
- The PSP menu title uses `VERSION`. The repository distributes source. Build packages stay local.

## Developer builds

```sh
./build.sh platinum   --rom "/path/to/Platinum.nds"   --dev
./build.sh soulsilver --rom "/path/to/SoulSilver.nds" --dev
```

`--dev` builds `dist/platinum-dev/` or `dist/soulsilver-dev/` with an on-screen fps counter and performance lines
written to `native-memlog.txt` next to the EBOOT: frame timing and GPU sync stats for both games, plus a
3D renderer profile and game-thread profile on Platinum. Normal builds have no on-screen counter.

FullDex logs naming-screen checkpoints to `keyboard-trace.txt` and detected fatal errors, aborts and keyboard memory check failures to `native-crash.txt`. Both files append across launches. Copy them along with `native-memlog.txt` after a crash. A freeze or loss of power may leave only the last checkpoint.

For a Platinum performance trace, place an empty `ride-profile.txt` beside `EBOOT.PBP` before starting.
Every 300 frames the game writes a `[RIDE]` summary to `native-memlog.txt`. Times are in microseconds.
Peak read and graphics wait times refer to the slowest frame in that interval. Copy the log before
the next launch, which replaces it. Remove the marker to disable tracing.

## How it works

1. `build.sh` checks your ROM and downloads the decompilation and NitroSDK-replacement sources at pinned commits
   (`third_party.lock`).
2. It applies pspoke's patches (`patches/`) and generates headers from the decompilation's data files.
3. It compiles the game's C code, the SDK libraries and pspoke's PSP platform layer (`port/`: memory/register
   emulation, threads, audio, file system, save, input, on-screen keyboard) for the PSP's MIPS CPU.
4. The DS 3D and 2D graphics commands are translated to the PSP GPU by pspoke's renderer. Its software 2D renderer
   is derived from melonDS and includes four bundled melonDS headers.
5. Everything is linked into `EBOOT.PBP`, which is checked against the PSP firmware loader's limits.

At runtime the game reads its data files (graphics, maps, sound) from your ROM on the memory stick.
