# Build configuration contract

Use [build.sh](../build.sh) for packages and [tests/run.sh](../tests/run.sh) for replays. Start with diagnostic Make variables unset. Make inherits exported variables, and several switches test for any nonempty value, including `0`. Omit a test switch to turn it off. For macros guarded by `#ifdef`, omit the definition entirely.

## Supported profiles

| Profile | Both games | Platinum | SoulSilver |
|---|---|---|---|
| Release | Default `DEV=0`, normal renderer, ROM cache on, firmware keyboard, no frame limit | FullDex with ride maps, `GAME_PROF` unset | `PSP_NATIVE_PLAY=1 PSP_NATIVE_PROBE_FRAMES=0` |
| Development | `--dev` sets `DEV=1` on the app and renderer. Adds FPS and frame timings | `GAME_PROF` and `G3_HWPROF` default to 1, ride maps off | Same play and frame settings as release. Set `G3_HWPROF=1` for 3D profiling |
| Replay | `DEV=0`, test hooks only as needed, normal renderer by default | Compile the frame bound and optional input header into the app | Play mode with a 100000-frame bound and runtime input script |
| Renderer verification | Replay with `--verify-renderer` and executable `PPSSPP_HEADLESS` | Link Platinum's `libverify-render.a` | Link SoulSilver's `libverify-render.a` |
| Uncached diagnostic | Add `-DNO_ROM_CACHE` to the app for a read comparison. Keep the selected play settings | Append to `EXTRA_CFLAGS` alongside `-DPSPOKE_FULLDEX` | Pass through `FRAME_DUMP_CFLAGS` |

Keep replay hooks, frame bounds, automatic naming, scripted keyboards, verifier archives and cache overrides out of distributed packages. Development output goes to `dist/<game>-dev/`, release to `dist/<game>/`.

Build one configuration at a time in each working directory. Both apps compare compiler options in `.compile-flags` and link settings in `.link-flags`. A link-only change rebuilds `frame.o` to trigger the SDK link. Each renderer tracks normal and verification options separately in `.renderer-flags` and `.verify-flags`. Keep these files with the objects. Make refreshes them when flags change. Imported objects follow their own build rules.

The five [QoL switches](QOL.md) default on and combine independently with either package profile. Each `--no-*` option disables its corresponding feature. [Display and layout](PSPOKE_CFG.md) select runtime configuration defaults. Choose one display (`area` by default) and one layout (`fulldex` by default). Selecting `dual` or `single` still builds the FullDex code.

## Application settings

Both apps set `PSP_NATIVE_MEMLOG=1`. Only `DEV=1` sets `PSP_NATIVE_DEV`. Use the app's additive flag variable for diagnostics to preserve SDK defines and object selection.

### [Platinum](../port/native-audio-app/Makefile)

- [platinum_flags](../scripts/phases.sh) pairs the exact `-DPSPOKE_FULLDEX` token in `EXTRA_CFLAGS` with the four generated `G2D_OBJS`. The token enables the abort wrap. [platinum.sh](../scripts/platinum.sh) also patches the overlays and adds the same token to `RENDER_EXTRA`. Preserve all three inputs.
- `DEV=0` with empty `GAME_PROF` selects `FULLDEX_RIDE_MAPS` in FullDex. Any nonempty `GAME_PROF`, **including 0**, selects `gameprof.o`, allocator and game-thread wraps, and excludes ride maps. Both paths wrap `LandDataManager_RenderLoadedMaps`. Use `GAME_PROF=1` alone for game profiling without the DEV overlay, or `DEV=1 GAME_PROF=` for DEV without game profiling. The latter also excludes ride maps.
- `PSP_NATIVE_PROBE_FRAMES` defaults to 0. A positive compile-time value bounds the run. For scripted input pair `-DPSP_NATIVE_SCRIPTED_INPUT` with `PSP_NATIVE_INPUT_SCRIPT` defined as a quoted header path. The former selects `osk_scripted.o` instead of `osk.o`. Use the quoting in `plat_build`. A bounded boot can omit both. Keep exactly one keyboard implementation.
- Choose **one of** `DOUBLE_SING=1` and `WARP_TO=map,x,z[,dir]` per scene, or omit both. Make accepts both together, but both diagnostics wrap `FieldTask_Run`.
- `WARP_TO` links `diag_warp.o`. Its optional inputs are `GIVE_ITEM`, `GIVE_MON`, `RUN_SCRIPT`, `FORCE_WEATHER`, `TEACH_MOVE`, `ALL_BADGES`, `GIVE_UG` and `UNDERGROUND`. Pair `UG_POS` with `UNDERGROUND=1`. `QOL_TEST` independently selects a Repel step test.
- For vertex tracing, `PSP_NATIVE_VERTEX_TRACE_EVERY` requires `PSP_NATIVE_VERTEX_TRACE`. `ROMFS_MEASURE` instruments the cached read path only.

### [SoulSilver](../port/soulsilver-native-core/nitromain-perf/Makefile)

- Direct Make defaults to probe mode (`PSP_NATIVE_PLAY=0`, 3600 frames). [soulsilver.sh](../scripts/soulsilver.sh) overrides both for play. A nonzero compiled limit enables the optional `probe-frame-limit.txt` override (1–100000). Zero skips the file. Use `OSK_AUTONAME` only for headless naming.
- `WARP_TO=map,x,z` enables `WARP_AFTER` (90 frames by default) and `WARP2_TO` (second warp on SELECT). **Make rejects** `WARP_TO` with `PARTY_LEVEL` because both wrap `PlayerAvatar_UpdateMovement`. `PARTY_LEVEL_EDGE` requires `PARTY_LEVEL`.
- Combine warp and party setup as in the replay fixtures. **Make rejects** `HATCH_NOW` with any `DIAG_GIVE_ANY` trigger because both wrap `HandleDaycareStep`. Triggers are `GIVE_PARTY`, `GIVE_SPECIES`, `GIVE_ITEMS`, `GIVE_BADGES`, `TEACH_MOVES`, `GIVE_ITEM_IDS`, `SET_VARS`, `SET_FLAGS`, `CLEAR_FLAGS`, `GIVE_FRIENDSHIP`, `REPEL_STEPS`, `GIVE_SEALS`, `GIVE_HOF` and `SAFARI_OBJ_LEVEL`.
- `GIVE_LEVEL` modifies `GIVE_SPECIES` (default level 10). `REPEL_FULL` modifies `REPEL_STEPS` (default refill 100). Neither modifier activates the hook on its own. `NO_WILD` and `DIAG_TILES` select separate hooks.

For either app, frame dumps require `PSP_NATIVE_FRAME_DUMP`, both half-open frame ranges (`PSP_NATIVE_DUMP_A0`, `PSP_NATIVE_DUMP_A1`, `PSP_NATIVE_DUMP_B0`, `PSP_NATIVE_DUMP_B1`) and a positive `PSP_NATIVE_DUMP_STEP` for the modulo operation. Use the same app flag channel as the uncached diagnostic.

## [Shared renderer](../port/native-stack-render/renderer.mk)

Both ports default to `OPT_PRESCAN`, `OPT_FASTDECODE`, the math optimizations listed in `OPT_REL`, asynchronous GE submission (`OPT_GE_ASYNC`) and dirty texture tracking (`OPT_TEX_DIRTY`). `DEV=1` appends `PSP_NATIVE_DEV` to `OPT_REL`. With `G3_HWPROF=1`, it also appends `PSP_NATIVE_G3_HWPROF` for sampled 3D timing. A command-line `OPT_REL` replaces that list and takes precedence over the append. Use `RENDER_EXTRA` for additive probes.

- Keep `OPT_TEX_DIRTY` paired with `vram_dirty.o` and write tracking. [SoulSilver's wrappers](../port/soulsilver-native-assets/renderer/Makefile) set `PSPOKE_SOULSILVER`, `PSPOKE_FULLDEX` and `PSPOKE_DIRECT_VRAM_STORES`. Preserve direct-store validation. Use `OPT_TEX=` to disable the shortcut when hooks are unavailable. Texture verification needs the shortcut enabled to exercise skipped hits. See [VRAM tracking](RENDERER.md).
- Both archives need `native_gpu.o` and `GPU2D_Soft.o`. Normal links use `libnative-render-gu2d.a` (copied as `libss-render.a` for SoulSilver). Verification uses separate `*.verify.o` objects with `PSPOKE_FULLDEX`, `PSP_NATIVE_DECODE_ORACLE`, `PSP_NATIVE_LIST_CACHE_VERIFY` and `OPT_TEX_VERIFY`. Select one matching archive via `RENDER_LIB`. The `check-renderer` target checks syntax with verification flags and strict pointer arithmetic and format diagnostics.
