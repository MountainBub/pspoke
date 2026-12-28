# pspoke tests

Run `bash tests/host.sh` for standalone checks without a ROM or emulator. These exercise the shared caches, VRAM page tracking and copy wrappers, layout, animation and replay verdicts. Synthetic logs and a generated PNG test the verdict logic without running either game.

The host suite needs Bash, GNU Make, Python 3 and C99/C++17 compilers. It also checks exclusive save
creation, missing and truncated files after resume, failed writes and flushes, wireless callback capacity,
uncached reads and release versus scripted keyboard selection. Run `bash tests/host.sh --sanitize` with
AddressSanitizer and UndefinedBehaviorSanitizer installed to instrument the C and C++ test executables.
The GitHub Actions host job runs both modes without ROMs or the PSP SDK.

`tests/run.sh` is the regression suite. It builds each game with `./build.sh`, checks the EBOOT against the PSP
loader limits, and then, if you have headless PPSSPP, replays recorded scenarios and reads the game's own log for
traps, missing overlays and the events each scenario is expected to reach.

```sh
# build + loader audit only (no emulator needed)
tests/run.sh --platinum-rom "path/to/Platinum.nds" --soulsilver-rom "path/to/SoulSilver.nds"

# with the emulator scenarios (about 25 minutes for everything, 5 for --quick); add --platinum-save <copy.sav>
# for the Platinum overworld scenarios (see below)
export PPSSPP_HEADLESS=/path/to/PPSSPPHeadless
tests/run.sh --soulsilver-rom "path/to/SoulSilver.nds"                 # every SoulSilver scenario
tests/run.sh --soulsilver-rom "path/to/SoulSilver.nds" --quick         # smoke scenarios only
tests/run.sh --soulsilver-rom "path/to/SoulSilver.nds" --only catch,qol-repel-yes
tests/run.sh --list
```

Replay checks reject missing frame-limit exits, unexpected traps and renderer verification mismatches when reported. Spear Pillar requires map 220, script 4 and overlay 100. These markers confirm scene entry only. Visual correctness and frame times still need separate checks.

Results go to `.work/tests/`: `summary.txt`, and for each scenario `<name>.log` (PPSSPP log with the game's
`native-memlog.txt` appended) and `<name>.png` (the last frame). The runner ends by relinking the normal build, so
`dist/` is left as `./build.sh` produces it. `--skip-build` reuses the existing `.work` tree without rebuilding first.

The Platinum replay build uses the release FullDex flags, G2D objects and configuration, plus a frame
limit and scenario-specific diagnostics. The boot check expects the default PCM mixer.
`--skip-build`, `--only` and `--quick` require headless PPSSPP. Explicitly requested cases that
cannot run fail the suite. Without an explicit filter, missing optional saves count as skips.

Run this before opening a pull request. The QoL scenarios (`qol-*`) expect the default build switches; they fail on
purpose on a `--no-trade-evos` or `--no-repel-prompt` build.

## Headless PPSSPP

The scenarios need `PPSSPPHeadless`, PPSSPP's command-line build. It is not in the release downloads, so build it
from source (about 10 minutes):

```sh
git clone --recurse-submodules https://github.com/hrydgard/ppsspp.git
cd ppsspp && cmake -B build -DHEADLESS=ON -DCMAKE_BUILD_TYPE=Release && cmake --build build -j8
export PPSSPP_HEADLESS=$PWD/build/PPSSPPHeadless
```

Timings in the emulator say nothing about the real PSP (headless runs about six times faster than the hardware),
and PPSSPP does not enforce the 32 MiB loader limit; the loader audit does. The suite passing is not a substitute
for trying a build on a PSP.

## How a scenario works

- `tests/fixtures/soulsilver/*.sav` are 512 KiB save files created by playing the game in the emulator (no ROM data,
  not anyone's real save). The runner copies them into the throwaway memory stick that
  `port/soulsilver-native-core/nitromain-perf/run_probe.py` stages; your own saves are never read.
- `port/soulsilver-native-core/nitromain-perf/input-*.txt` are recorded inputs: one line per change,
  `frame buttons-hex x y` (`0x2000` A, `0x4000` B, `0x10` up, `0x40` down, `0x80` left, `0x20` right, `0x8`
  Start, `0x1` Select, `0x200` R, `0x100` L). Frames must strictly increase. Use `0x101` (Select + L) to toggle stylus mode.
  Move the cursor with analog X/Y (centered at 128,128) and hold Circle to touch the screen. `port/soulsilver-native-play/maploader/gen_script.py`
  writes one from short tokens (`A`, `W300`, `U8`, `a12` = tap A 12 times).
- The test relink passes `PSP_NATIVE_PROBE_FRAMES` so `probe-frame-limit.txt` in the stage folder ends the game
  after the scenario's last input plus a margin, printing `[NATIVE-FRAME] clean bounded probe exit`.
- Some scenarios relink with diagnostic make variables from the SoulSilver Makefile (`WARP_TO`, `NO_WILD`,
  `GIVE_SPECIES`, `REPEL_STEPS`, ...) that set the scene up on the copied save. These wrap game functions at link
  time and never exist in a normal build.
- A scenario fails when the log has a trap line (`[FATAL]`, `GF_ASSERT`, `SS-MISSING`, an invalid address), no
  clean exit, or misses its expected events (`overlay:<id>` = the game loaded that DS overlay, e.g. 12 = battle,
  54 = Options; `log:<text>` = a line the port prints).

## Scenarios

| Name | What it covers |
|---|---|
| `boot` (Platinum) | Blank save through the title and intro for 60 s of game time; sound engine ready, no traps. |
| `quit-combo` (Platinum) | Holds L+R+SELECT on the title screen. FullDex must continue to the frame limit because HOME handles exit. |
| `fast-forward` (Platinum) | SELECT+□ on the title screen turns on 2x fast-forward (`[FF]` log line); the game must keep running to the frame bound. |
| `weather-snow`, `weather-sand`, `weather-ash` (Platinum) | A new game on a blank save (`newgame-warp.h`), then a warp into Snowpoint City, Route 228 and Route 227. Their snow, sand and ash particles keep pointers in s64 work slots off ARM: snow and sand failed an s32-sized size check, ash wrote s32 and read s64 (a NULL read). |
| `weather-thunder` (Platinum) | The same new game, warped to Route 212 South with `FORCE_WEATHER=4` (diag_warp.c). The lightning task was allocated 40 bytes and wrote 64. |
| `spear-pillar` (Platinum) | Runs Cyrus's summoning cutscene at Spear Pillar (`RUN_SCRIPT=4` in diag_warp.c) through to the distorted Spear Pillar after Giratina appears. The scene overflowed the 3D vertex chunk (`[NATIVE-RENDER] vertex overflow`) and used display capture for motion blur, which the renderer refused. |
| `bag-dial-cancel`, `ug-trap-cancel`, `ug-shops`, `pc2f-confirm-cancel` (Platinum) | Cancel in the Bag's touch dial, the Underground trap/sphere menus, the Underground vendor's buy/sell menus and the Pokémon Center 2F confirm menu. `MENU_CANCEL` zero-extended through a u32 used to call 0xFFFFFFFE, run a freed list, trade item 0xFFFFFFFF or do nothing. Test hooks `GIVE_UG=1` and `UG_POS=x,z` in diag_warp.c. |
| `oreburgh-belts` (Platinum, needs `--platinum-save`) | Warps to the south end of Oreburgh City and walks toward the Mine; the long conveyor belts (bounding boxes larger than the view) must still be drawn ten steps in. Caught the box-test bug. |
| `floaroma-gate` (Platinum, needs `--platinum-save`) | Warps to Floaroma Town's south gate. Its translucent arch and shade are submitted before the ground; drawn in submission order they were a solid black block. Frame 1940 shows the arch before the player reaches Route 204. Screenshot check by eye (`.work/tests/floaroma-gate.png`). |
| `underground` (Platinum, needs `--platinum-save`) | Warps to Oreburgh City and enters the Underground the way the Explorer Kit does (comms prompt, save, descent). Crashed before the ROM file-name lookup ignored case and the WM implementation existed. The diagnostic checks that wireless initialization succeeds during entry. A second peer is not required. |
| `sing-double` (Platinum, needs `--platinum-save`) | A trainer double battle (`DOUBLE_SING=1`, `diag_double.c`) where all four Pokémon are Clefairy that know only Sing; one turn of both sides singing. Sing's notes are polygon particles, which aborted in the SDK port's `MTX_Scale43_` stub. |
| `move-relearner` (Platinum, needs `--platinum-save`) | Warps in front of the Pastoria move relearner with a Heart Scale (`GIVE_ITEM=93:1`), replaces the first move with Fly in the disposable copy so an early starter has a move to relearn, and scrolls down to CANCEL. Requires overlay 91. The CANCEL row used to be read as a move and hit an assertion. |
| `start-menu-exit` (Platinum, needs `--platinum-save`) | Opens the start menu and chooses Exit with A, which used to jump to address 0xFFFFFFFE. |
| `fly` (Platinum, needs `--platinum-save` that has visited Jubilife) | Teaches Fly to the first Pokémon (`TEACH_MOVE=0:19 ALL_BADGES=1`) and flies from Oreburgh to Jubilife. Requires town map overlay 80. One frame of the take-off overflows the sprite buffer, which used to trip a kept assertion. |
| `smoke` | Violet City: continue a save and walk around. |
| `pc`, `easychat`, `pokedex`, `apricorn`, `vs-recorder`, `trainer-card`, `options*` | Each replay must load its menu overlay. The Trainer Card and Options screenshots stop inside the menu. The `options-*` variants exercise different ways to leave Options. |
| `catch` | Route 31 wild battle and a catch (battle overlay 12); also checks the field-move buffs are in the loaded move table. |
| `geonet` | Pokégear globe (the 1024x512 texture that must be downscaled; overlay 69). |
| `gym-pryce` | Mahogany Gym battle at Lv100 with particle-heavy moves. |
| `ice-mahogany` | Warps into Mahogany Gym's first room and walks every direction for 90 s. Sliding on its ice used to hit two untranslated movement functions (`[SS-MISSING] sub_0205D240`). |
| `move-reminder` | Talks to the Blackthorn Move Maniac with a Heart Scale and relearns a move. Overlay 68's state handlers were never translated (`[SS-MISSING]` on the first step). |
| `dowsing` | Opens the Bag, taps the Key Items pocket in stylus mode and uses the Dowsing MCHN; its touch-screen radar (overlay 28) was untranslated. |
| `frontier-factory`, `frontier-tower`, `frontier-hall`, `frontier-castle`, `frontier-arcade` | Start a challenge in each Battle Frontier facility and reach a battle (overlay 12). The Factory uses rentals. The other facilities use `GIVE_PARTY` with three level-100 Pokémon capped to 50. The Frontier was untranslated; the Factory and Hall then crashed in the decomp C's battle setup. |
| `feature-mail` | Give Grass Mail from the Bag, write it (Easy Chat), then read it from the party (overlay 56). |
| `feature-mailbox` | Send the mail to the PC and read it from PC > Mailbox (overlay 103). |
| `mailbox-letter` | Open the Mailbox on the bedroom PC in New Bark Town and read the starting letter in PPSSPP’s interpreter to catch unaligned graphics reads. SDK fix and replay by [AmerPupo in upstream commit 998516a](https://github.com/IbrahimIrfan/pspoke/commit/998516a2923b80e184e0c27827429d3f371f7e2e). |
| `feature-ball-capsule` | PC > Ball Capsule with seals (overlay 57, whose static initializer the native overlay loader now runs). |
| `feature-photo-album` | Cameron takes a photo at Olivine Lighthouse 5F (needs the replay date, a Saturday); view it in PC > Photo Album (overlay 109). |
| `feature-hall-of-fame` | PC > Hall of Fame with a recorded entry (GIVE_HOF) (overlay 64). |
| `feature-photo-studio` | Goldenrod Tunnel dress-up and the framed portrait (overlay 41). |
| `feature-pal-pad` | Pal Pad > Register Friend Code: enter a code and reach the confirm screen. OK crashed (stale VBlank callback) and the code came back as garbage (64-bit String_atoi). |
| `feature-safari-areas` | Safari Zone Gate area customizer: swap two areas (overlay 108). |
| `feature-safari-objects` | Start a Safari game and place an object (overlay 108). |
| `rocket-radio-tower` | Team Rocket grunt sight line in the Radio Tower (overlay 117) into a battle. |
| `qol-friendship-evo`, `qol-trade-item-evo`, `qol-trade-level-evo` | Require the evolution task to start for Chimecho (358), Steelix (208) or Alakazam (65), respectively. Opening the Bag alone loads overlay 15. |
| `qol-repel-yes`, `qol-repel-no` | The repel re-use prompt, both answers. |

## Adding a scenario

1. Pick or make a fixture: play to the spot in the emulator (`run_probe.py` keeps the synthetic save in its run
   folder) and copy the `.sav` into `tests/fixtures/<game>/`. Keep it synthetic: never a save with someone's real
   progress.
2. Record the inputs (`gen_script.py` or by hand) into `port/soulsilver-native-core/nitromain-perf/input-<name>.txt`,
   and check the run's `screen.png` shows what you meant.
3. Add an `ss_case` line to `tests/run.sh` with the events the log must contain, and list it here.

## Platinum scenarios and `--platinum-save`

Platinum has no committed save fixture yet, so scenarios that need the overworld take a save you supply:
`--platinum-save path/to/copy.sav` (or `PLATINUM_SAVE=...`). Only a copy is ever staged; the file is never modified.
Any save that continues into the overworld works, because the scenario warps where it needs to go with the
`WARP_TO=<mapHeaderId>,<x>,<z>` diagnostic (`port/native-audio-app/diag_warp.c`; map ids are the decompilation's
`MAP_HEADER_*` enum values, e.g. Oreburgh City 45, Oreburgh Mine B1F 198). Platinum inputs are compiled in from
`tests/platinum/*.h` (`struct ScriptEvent{first,last,bits,x,y,down}`, PSP button bits, optional touch point).
Without `--platinum-save` these scenarios are reported as skipped.

## Not covered yet

- Platinum overworld scenarios still require a user-supplied save. New scripted scenarios must
  supply their own input header through `plat_case` in `tests/run.sh`.
- Nothing here measures performance or sound on the real PSP; see `docs/DEVELOPING.md` for the `--dev` build's
  on-card logging.
