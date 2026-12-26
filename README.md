# pspoke MountainBub Fork

Play Pokémon Platinum and SoulSilver natively on PSP. This independent fork of
[IbrahimIrfan/pspoke](https://github.com/IbrahimIrfan/pspoke) compiles the games for PSP using community
decompilations and your own legally dumped cartridge.

![Status: beta](https://img.shields.io/badge/status-beta-yellow) ![Platform: PSP](https://img.shields.io/badge/platform-PSP-blue) ![Fork version: 0.1.0-beta](https://img.shields.io/badge/fork%20version-0.1.0--beta-blue) [![License: GPL-3.0](https://img.shields.io/badge/license-GPL--3.0-green)](LICENSE)

## What this fork adds

- FullDex widescreen layouts by default, with most testing on Platinum.
- Rendering improvements for weather, battle effects and overworld scenes.
- [Experimental local wireless](docs/ADHOC.md) for Platinum on two WLAN-capable PSPs.
- Raw 512 KiB Nintendo DS saves for both games.

**Beta. Back up your saves.** Saves from the original pspoke PC branch contain extra data and need
conversion. Renaming them will not work. For a raw DS save, use `Platinum.native.sav` or
`SoulSilver.native.sav` in the game's folder. Both games create a missing save at launch.

## Status

| Game | ROM the build accepts (SHA1) | State |
|---|---|---|
| Pokémon Platinum (US, Rev 1) | `0862ec35b24de5c7e2dcb88c9eea0873110d755c` | Playable. Around 30 fps most of the time, dropping during heavier action. |
| Pokémon SoulSilver (US) | `f8dc38ea20c17541a43b58c5e6d18c1732c7e582` | Playable. Around 30 fps most of the time, dropping during heavier action. |

| Platform | Compatibility |
|---|---|
| PPSSPP, PSP-2000 and PSP-3000 | Tested |
| PSP-1000 | Unsupported (32 MB RAM limit) |
| PSP Go, PSP-E1000 (Street), PS Vita/PSTV running Adrenaline | Unverified |

SoulSilver’s FullDex layouts have had less testing. Other ROM revisions and regions, microphone features
and internet services are unsupported.

## Local wireless (ad hoc)

Platinum has experimental local multiplayer using the PSP's ad hoc networking. It is enabled by default
(`adhoc=on` in `pspoke.cfg`) and requires two WLAN-capable PSPs running the same build. Local battles, trades and
Underground communication are available for testing; full battles, trade save persistence and disconnect recovery
still need validation. Use backed-up or disposable saves.

This is a local PSP-to-PSP protocol, not Nintendo Wi-Fi Connection or DS interoperability. SoulSilver's local
multiplayer remains unsupported. See the [ad hoc guide](docs/ADHOC.md)
for setup, limitations and the optional radio test.

## Building

Use Linux or macOS with internet access and about 3 GB of free space. See the
[installation guide](docs/INSTALL.md) for prerequisites and WSL notes.
Clone this fork and run the command for your game from the project root.

```sh
./build.sh platinum   --rom "/path/to/Platinum.nds"
./build.sh soulsilver --rom "/path/to/SoulSilver.nds"
```

The build checks your ROM against the SHA1 above and downloads pinned sources and the PSP toolchain.
Use `./build.sh setup` to prepare the toolchain separately or set `PSPDEV` to an existing installation.
`./build.sh clean` removes generated builds and test output while keeping downloads and any archived releases.

- Choose a starting layout with `--layout fulldex|dual|single` and scaling with
  `--display area|nearest|bilinear|integer|dswide`. The defaults are `fulldex` and `area`.
- Edit [pspoke.cfg](docs/PSPOKE_CFG.md) beside the EBOOT to change settings without rebuilding.
- See [quality-of-life options](docs/QOL.md) for disabling instant text, trade evolution changes,
  Repel prompts, forgettable HMs and field-move buffs.
- Optional [menu artwork](art/README.md) can be supplied before building.

## Install on the PSP

Use a PSP with custom firmware that supports homebrew. Connect the memory stick and replace the example paths.

```sh
scripts/install.sh platinum   "/Volumes/<memory stick>" "/path/to/Platinum.nds"
scripts/install.sh soulsilver "/Volumes/<memory stick>" "/path/to/SoulSilver.nds"
```

The installer verifies the EBOOT and ROM, preserves existing settings and saves, and refuses an invalid
installed ROM. For a manual install, copy the build folder into `PSP/GAME/` and add your ROM inside it.

| Build folder | ROM filename |
|---|---|
| `dist/platinum/NativePlatinum/` | `Platinum.nds` |
| `dist/soulsilver/NativeSoulSilver/` | `SoulSilver.nds` |

Launch the game from the PSP Game menu. Leave CPU speed at its default.

## FullDex controls

Both games use the standard DS button mappings (○ = A, ✕ = B, △ = X, □ = Y, L, START, SELECT and D-pad).
Platinum also forwards R as the DS R button; SoulSilver reserves R for stylus mode. The screen and stylus controls
differ between the two games, regardless of the starting layout set in `pspoke.cfg`.

| Action | Platinum | SoulSilver |
|---|---|---|
| Switch screens / toggle stylus mode | SELECT + L | SELECT + L, R or SELECT + ✕ |
| Move stylus cursor | Analog stick in stylus mode | Analog stick in stylus mode |
| Tap touch screen | ○ in stylus mode | L in stylus mode |
| Toggle dual / single-screen view | SELECT + △ | SELECT + △ |
| Toggle fast-forward | SELECT + □ | SELECT + □ |
| Return to PSP menu | HOME | L + R + SELECT (waits for the save to finish) |

In the standard dual-screen view, the touch screen becomes the large panel when stylus mode is active. Fast-forward runs the game
at up to 2x speed; actual speed depends on the scene and hardware. Music and sound stay at normal speed.
Always finish saving before exiting either game.

See the [configuration guide](docs/PSPOKE_CFG.md) for display, layout and other FullDex settings.

## Bug reports and contributing

Report problems to **this fork’s issue tracker**. Include the game, fork version, commit, PSP model,
firmware, steps to reproduce and, if available, `native-memlog.txt`. For build failures, include your OS.

See the [developer guide](docs/DEVELOPING.md) for profiling, packaging and build details,
[tests](tests/README.md) for regression checks and [porting notes](NOTES.md) for hardware findings.

The repository includes five synthetic SoulSilver save fixtures under `tests/fixtures/soulsilver/`.
Please keep ROMs, game assets, personal saves and prebuilt EBOOTs out of commits and issue reports.

> **Written by AI.** The code, patches, tests, documentation and scripts added or modified by this fork were written by AI.

## Credits and licenses

This unofficial project is independent of the original maintainer, Nintendo, Game Freak, Creatures
and The Pokémon Company. It is provided without warranty under the [GPL v3](LICENSE).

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

pspoke MountainBub Fork is licensed under the **GNU General Public License v3.0** (`LICENSE`) because its renderer
is derived from melonDS. The bundled ndspy package and melonDS headers retain their respective license notices. Other pinned
upstream projects are fetched at build time as listed in `third_party.lock`; check each project's license separately.
The games are the property of their respective owners.
