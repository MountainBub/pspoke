# PSpoke MountainBub Fork

An unofficial fork of [pspoke](https://github.com/IbrahimIrfan/pspoke), maintained independently. It uses its own
version numbering; report fork-specific bugs to this fork's issue tracker, not upstream.

[Configuration guide for `pspoke.cfg`](docs/PSPOKE_CFG.md)

[Experimental local PSP multiplayer and radio test](docs/ADHOC.md)

![Status: beta](https://img.shields.io/badge/status-beta-yellow) ![Platform: PSP](https://img.shields.io/badge/platform-PSP-blue) ![Fork version: 0.1.0-beta](https://img.shields.io/badge/fork%20version-0.1.0--beta-blue) [![License: GPL-3.0](https://img.shields.io/badge/license-GPL--3.0-green)](LICENSE)

Pokémon Platinum and SoulSilver running **natively on a PSP**. The game is compiled into a real PSP program
(it is not an emulator), so it runs at close to full speed on real hardware (tested on a PSP-3001).

The focus of this fork is bringing the FullDex experience to PSP, especially for Platinum. FullDex is the
recommended layout and is selected by default for both games. Use `--layout dual` or `--layout single` to choose
an alternative.

> **Beta.** PSpoke MountainBub Fork is still in beta: expect bugs, and keep backups of your saves. Bug reports and
> contributions are very welcome; see [Bug reports and contributing](#bug-reports-and-contributing).
>
> **Save compatibility.** Save files produced by the original PSpoke branch are **not** compatible with this fork:
> that branch stores extra PC-only bytes, so its save files are not in the Nintendo DS format. This fork uses the
> exact Nintendo DS layout instead: `Platinum.native.sav` and `SoulSilver.native.sav` are raw 512 KiB
> (524,288-byte) saves, like a DS cartridge or emulator save. Renaming an original-branch save does not convert it.
> Back up all saves before experimenting.

> **Bring your own ROM.** The current source tree contains no ROM dumps, game media, save files or prebuilt EBOOTs.
> Earlier commits inherited from the original project include synthetic test-save fixtures, not real player saves.
> This repository contains build scripts, PSP platform code and patches; you build the EBOOT yourself from the
> community decompilation projects and **your own legally dumped cartridge**.
>
> This fork is not associated with or endorsed by the original pspoke maintainer, Nintendo, Game Freak, Creatures or
> The Pokémon Company. Please don't ask for or post links to ROMs or prebuilt builds in issues.

> **No warranty.** PSpoke MountainBub Fork is provided as is, without warranty of any kind. Use it at your own risk:
> the author is not liable for anything that happens to your PSP, memory stick, saves or computer, and building it
> yourself is your responsibility. It is your responsibility to comply with the laws that apply to you, including
> only using a dump of a game you own. See the [LICENSE](LICENSE) (GPL-3.0, sections 15 and 16).

> **Written by AI.** The code, patches, tests and documentation in this repository were written by AI.

## Status

| Game | ROM the build accepts (SHA1) | State |
|---|---|---|
| Pokémon Platinum (US, Rev 1) | `0862ec35b24de5c7e2dcb88c9eea0873110d755c` | Playable. Around 30 fps most of the time, dropping during heavier action. |
| Pokémon SoulSilver (US) | `f8dc38ea20c17541a43b58c5e6d18c1732c7e582` | Playable. Around 30 fps most of the time, dropping during heavier action. |

Sound works. Both games include a few [quality-of-life changes](#quality-of-life-changes); each can be turned off at
build time.

## Not supported yet

- **Wi-Fi and online features:** GTS, Wi-Fi Plaza, online trades and battles, Mystery Gift over the internet.
- **Microphone** features.
- **Other versions and regions:** only the two US ROMs listed above build (no HeartGold, Diamond/Pearl or
  non-English releases).
- **Windows:** untested for building and running the games; the toolchain setup is confirmed on WSL2 (Ubuntu).
  Building works on macOS and Linux.

## What you need

- A PSP-2000, 3000, Go or E1000, or a PS Vita/PSTV running Adrenaline, with custom firmware that can launch
  homebrew (tested: PSP-3001 on ARK-4). **The PSP-1000 does not work** (see
  [upstream issue #10](https://github.com/IbrahimIrfan/pspoke/issues/10)): it has 32 MB of RAM and the port needs
  about 38 MB,
  and that comes from the port's memory layout, not a setting. Making it fit is an open issue.
- Your own ROM dump of the game (the build checks the SHA1 above).
- A Mac or a Linux PC with about 3 GB of free disk space and an internet connection.

You don't need to install the PSP toolchain or any libraries yourself: the build downloads a pinned copy of the
PSP compiler ([PSPDEV](https://github.com/pspdev/pspdev), about 150 MB) into the project folder the first time.

## Building

Clone this fork from its GitHub page, then run:

```sh
./build.sh platinum   --rom "/path/to/Platinum.nds"
./build.sh soulsilver --rom "/path/to/SoulSilver.nds"
```

Platinum builds default to FullDex. Use `--layout dual` or `--layout single` to choose another starting layout;
these flags set `pspoke.cfg`.

`build.sh` checks for the few tools it needs (git, python3, make, patch, rsync, curl) and offers to install any that
are missing. Details and per-platform notes (macOS, Linux, Windows/WSL) are in [docs/INSTALL.md](docs/INSTALL.md).

`build.sh` verifies the ROM's SHA1 (see the table above), and on the first run downloads the pinned toolchain
(about 150 MB) and the decompilation sources (about 1 GB), so the first build takes 10-20 minutes; incremental
builds are much faster. The output is `dist/platinum/NativePlatinum/EBOOT.PBP` or
`dist/soulsilver/NativeSoulSilver/EBOOT.PBP`.

Options:

- `./build.sh setup` checks the requirements and fetches the toolchain without building.
- `./build.sh clean` removes the build output (downloads are kept).
- `PSPDEV=/path/to/pspdev` uses an existing toolchain instead of the downloaded one.
- `--dev` builds the instrumented version described under [Developer builds](#developer-builds).
- `--display` picks how the main screen is scaled to the PSP's display (the DS is 256x192, the PSP 480x272):
  - `nearest` (default): 1.42x with sharp pixels. Crisp, but some pixel rows and columns come out doubled and
    others not, so lines are slightly uneven and scrolling can shimmer.
  - `bilinear`: the same size with smoothing. Even and steady, a little softer.
  - `integer`: exactly 1:1 (256x192, centred with black borders). Perfectly crisp and even, but small.

  The choice is stored in `pspoke.cfg` next to the EBOOT, so you can also change it on the memory stick without
  rebuilding: edit the line to `display=bilinear`, `display=integer` or `display=nearest`.
- `--layout` sets the starting display mode in `pspoke.cfg`: Platinum defaults to `fulldex`, which enables
  FullDex's scene-specific layouts. Use `--layout dual` to show both DS screens or `--layout single` to show
  one original screen at a time.
  SELECT + △ switches between dual and single-screen views while playing. Edit `layout=dual` or
  `layout=fulldex` beside the EBOOT to switch FullDex on or off.
- Platinum uses software PCM mixing by default. To compare the PSP voice mixer, add
  `audio=sas` on its own line in `pspoke.cfg` beside the EBOOT and restart the game.
  Set `audio=pcm` or remove the line to switch back. The startup entry in
  `native-memlog.txt` identifies the active mixer.
- For a menu icon and background, put `ICON0.PNG` (144x80) and `PIC1.PNG` (480x272) in `art/platinum/` or
  `art/soulsilver/` before building (see [art/README.md](art/README.md)).

## Fork version and packages

This fork starts at **v0.1.0-beta**, as recorded in `VERSION`. Its version numbering is independent of upstream pspoke
releases. Versioned packages live in `dist/releases/`; the `LATEST` file identifies the newest package version.
Each package includes its version and checksums for the EBOOT and configuration. Run
`bash scripts/publish-version.sh <built-game-folder>` for Platinum, or append `soulsilver` for a
NativeSoulSilver package. Published versions are never overwritten.

## Quality of Life changes

Both games get a few small changes. They are all on by default, and each can be turned off with a build flag
(`./build.sh platinum --rom ... --no-trade-evos`, for example). They only change how the game behaves in RAM; your
ROM and the save format are untouched, so a save moves between builds with different flags.

| Change | Flag to turn it off |
|---|---|
| Instant text | `--no-instant-text` |
| Trade evolutions without trading | `--no-trade-evos` |
| "Use another?" prompt when a Repel wears off | `--no-repel-prompt` |
| HM moves can be forgotten | `--no-forget-hms` |
| Cut, Rock Smash and Whirlpool buffed | `--no-move-buffs` |

[docs/QOL.md](docs/QOL.md) has the details: every affected Pokémon and item, and what differs between the two games.
Changing a flag only rebuilds the handful of files it touches, so switching is quick.

## Install on the PSP

Connect the memory stick (USB mode) and run:

```sh
scripts/install.sh platinum   "/Volumes/<memory stick>" "/path/to/Platinum.nds"
scripts/install.sh soulsilver "/Volumes/<memory stick>" "/path/to/SoulSilver.nds"
```

This installs the EBOOT and ROM in `PSP/GAME/NativePlatinum/` or `NativeSoulSilver/`.
Both games create a missing save on first launch.
Existing saves are preserved. For manual installation use these files.

```
PSP/GAME/NativePlatinum/EBOOT.PBP                <- dist/platinum/NativePlatinum/EBOOT.PBP
PSP/GAME/NativePlatinum/Platinum.nds             <- your ROM
PSP/GAME/NativePlatinum/Platinum.native.sav      <- created automatically on first launch

PSP/GAME/NativeSoulSilver/EBOOT.PBP              <- dist/soulsilver/NativeSoulSilver/EBOOT.PBP
PSP/GAME/NativeSoulSilver/SoulSilver.nds         <- your ROM
PSP/GAME/NativeSoulSilver/SoulSilver.native.sav  <- created automatically on first launch
```

Then launch it from the PSP's Game menu. Keep the CPU at the default speed; the game sets 333 MHz itself.

**Controls for standard layout** (see [FullDex controls](#fulldex-platinum-for-psp-experimental) when using `layout=fulldex`)

The PSP buttons map to the DS buttons (○ = A, ✕ = B, △ = X, □ = Y, L, START, SELECT, D-pad). In the standard layout,
R is reserved for stylus mode instead of being sent as the DS R button. In dual layout, the two DS screens share
the PSP display, one large and one small:

- **R** or **SELECT + ✕** toggles stylus mode. Standard SoulSilver also accepts **SELECT + L** for this.
  In stylus mode the analog stick moves the cursor and **L** taps the screen. The touch screen becomes the large
  panel in dual layout; in single layout, stylus mode selects which screen is shown.
- **SELECT + △** switches between dual layout and one screen at full height.
- **SELECT + □** toggles fast-forward: the game runs at up to 2x speed and `>>` shows in the corner. Music and sound
  stay at normal speed. On a real PSP the game is already close to its limit in busy areas, so expect nearly 2x in
  menus, text and quiet places, and less in big cities and battles.
- **L + R + SELECT** quits the game back to the PSP menu. If the game is saving, it waits until the save has
  finished (about two seconds after the last write) before quitting.

**Saves:** `Platinum.native.sav` / `SoulSilver.native.sav` are exact Nintendo DS save files: raw 512 KiB
(524,288 bytes), with no extra PC-only metadata. You can bring over a save from a DS emulator or cartridge dump by
renaming it. Saves produced by the original PSpoke PC branch are not compatible and must not be renamed or copied
without first converting them to the exact DS format. Back them up before experimenting.

## Developer builds

```sh
./build.sh platinum   --rom "/path/to/Platinum.nds"   --dev
./build.sh soulsilver --rom "/path/to/SoulSilver.nds" --dev
```

`--dev` builds `dist/platinum-dev/` or `dist/soulsilver-dev/` with an on-screen fps counter and performance lines
written to `native-memlog.txt` next to the EBOOT: frame timing and GPU sync stats for both games, plus a
game-thread profile and a 3D renderer profile on Platinum. Normal builds have no on-screen counter.

FullDex logs naming-screen checkpoints to `keyboard-trace.txt` and detected fatal errors, aborts and keyboard memory check failures to `native-crash.txt`. Both files append across launches. Copy them along with `native-memlog.txt` after a crash. A freeze or loss of power may leave only the last checkpoint.

For a Platinum performance trace, place an empty `ride-profile.txt` beside `EBOOT.PBP` before starting.
Every 300 frames the game writes a `[RIDE]` summary to `native-memlog.txt`. Times are in microseconds.
Peak read and graphics wait times refer to the slowest frame in that interval. Copy the log before
the next launch, which replaces it. Remove the marker to disable tracing. See [docs/DEVELOPING.md](docs/DEVELOPING.md).

## Bug reports and contributing

PSpoke MountainBub Fork is a beta, so reports and help are very welcome. Check this fork's GitHub Issues tab first
for known bugs. Enable Issues in this repository's GitHub settings so users can report them here.

**Found a bug?** Open an issue in this fork's issue tracker, not in the original pspoke repository, with:
- the game and what happened (what you did right before, and whether it happens again),
- your PSP model and firmware, and your computer's OS if the build failed,
- the fork version from `VERSION` and the commit (`git rev-parse --short HEAD`),
- if you can, `native-memlog.txt` from the game's folder on the memory stick (a `--dev` build logs more detail).

Please don't attach or link ROMs, saves from someone else's game, or prebuilt EBOOTs.

**Want to contribute?** Pull requests are welcome (run `tests/run.sh` first; see [tests/README.md](tests/README.md)), especially for:
- **Windows support** (building natively or confirming WSL works),
- **other games:** Diamond/Pearl, HeartGold, and other regions or languages of Platinum/SoulSilver,
- anything under [Not supported yet](#not-supported-yet),
- testing on other PSP models and firmware.

[docs/DEVELOPING.md](docs/DEVELOPING.md) explains how the build and the code are laid out, and [NOTES.md](NOTES.md)
collects the hardware, porting and testing lessons learned so far (read it before debugging on a real PSP). The same rules apply to
contributions: no ROM data, game assets or prebuilt EBOOTs in commits (changes to the decompilations go in `patches/`).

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

## Credits and licenses

PSpoke MountainBub Fork builds on the original pspoke project and years of reverse engineering and tooling by
others, and the people behind that work deserve the credit far more than this project does. In particular:
**[pret](https://github.com/pret)** and its contributors, whose Platinum and HeartGold/SoulSilver
decompilations are what everything here is built on; **[cybervisi0n](https://github.com/cybervisi0n)**, whose PC
port of Platinum and libntr SDK replacement are the foundation pspoke builds on; **[antonsynd](https://github.com/antonsynd)**
for the HeartGold/SoulSilver decompilation fork that made SoulSilver possible; **[RoadrunnerWMC](https://github.com/RoadrunnerWMC)**
for ndspy; **[lhearachel](https://github.com/lhearachel)** for metang; and the
[melonDS](https://github.com/melonDS-emu/melonDS) and [PSPDEV](https://github.com/pspdev) contributors.
If you find pspoke useful, their projects are the ones to thank and support.

- [pret](https://github.com/pret) and contributors: the Pokémon decompilation projects.
- [IbrahimIrfan/pspoke](https://github.com/IbrahimIrfan/pspoke): the original pspoke project and foundation for this
  fork.
- [cybervisi0n/pokeplatinum](https://github.com/cybervisi0n/pokeplatinum), [libntr](https://github.com/cybervisi0n/libntr)
  (MIT), libntrsystem, libntrdwc, libntrwifi, libvct: Platinum port base and NitroSDK replacement.
- [antonsynd/pokeheartgold-slop](https://github.com/antonsynd/pokeheartgold-slop): HeartGold/SoulSilver decompilation fork.
- [mamesj/fulldex](https://github.com/mamesj/fulldex): the upstream FullDex project (itself forked from ClickingMaster/ssrecomp).
- [guilhermeG23/pokemon-fulldex](https://github.com/guilhermeG23/pokemon-fulldex), a fork of mamesj/fulldex:
  the specific FullDex scene rules and battle UI adaptation used here at commit `6ced2c1` (GPLv3).
- [melonDS](https://github.com/melonDS-emu/melonDS): pspoke includes four headers from melonDS and derives its
  software 2D renderer from melonDS's implementation. The headers retain their GPL-3.0-or-later notices
  (`third_party/melonDS/README.md`).
- [pret/pokeheartgold](https://github.com/pret/pokeheartgold): used to check SoulSilver asset ordering.
- [ndspy](https://github.com/RoadrunnerWMC/ndspy) (GPL-3.0, bundled): its Python package reads the overlay table
  from your SoulSilver ROM. Its license is included at
  `port/soulsilver-native-data/python/ndspy-4.2.0.dist-info/LICENSE`.
- [metang](https://github.com/lhearachel/metang), [PSPDEV](https://github.com/pspdev).

PSpoke MountainBub Fork is licensed under the **GNU General Public License v3.0** (`LICENSE`) because its renderer
is derived from melonDS. The bundled ndspy package and melonDS headers retain their respective license notices. Other pinned
upstream projects are fetched at build time as listed in `third_party.lock`; check each project's license separately.
The games are the property of their respective owners.
