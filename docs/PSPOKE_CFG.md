# pspoke.cfg reference

This guide covers Platinum settings. Keep `pspoke.cfg` beside `EBOOT.PBP`, usually in `PSP/GAME/NativePlatinum/`. PPSSPP uses the same folder inside its virtual Memory Stick.

Quit the game, edit the file in a plain text editor, save it and relaunch the game. Use lowercase, one `key=value` per line, without spaces, quotes or trailing comments. Keep each key only once. Back up your file before installing an update that includes a new copy.

## Switch FullDex on or off

Set `layout=fulldex` to enable FullDex, `layout=dual` to show both DS screens, or `layout=single` to show one
original screen at a time.

```ini
layout=fulldex
```

A fresh `./build.sh platinum` writes `layout=fulldex` by default. Pass `--layout dual` or `--layout single`
to select another starting view.
Local wireless play defaults to on even if the configuration file is missing. The defaults below describe what
the game does **when a line is missing**.

## Screen and filtering

### `display`

| Value | What you see |
| --- | --- |
| `nearest` (default) | Sharp pixel edges. Scaling to the PSP screen gives some rows and columns more space than others. |
| `bilinear` | Smooths uneven pixel edges by blending neighboring pixels. Adjust overworld detail with `sharpness`. |
| `area` | FullDex uses pixel coverage to scale supported overworld scenes and bilinear filtering for menus. |
| `integer` | Centers a 256×192 DS image at one PSP pixel per DS pixel. Disables FullDex widescreen composition. |
| `dswide` | Centers the FullDex widescreen view in a smaller 340×192 region. Use it to compare the original pixel scale while keeping the wider field of view. |

### `sharpness`

FullDex accepts a whole number from **0 to 100**. The default is **35**. This controls how much nearest-neighbor detail is mixed into the bilinear overworld image. It leaves menus alone. The area scaling pass ignores this setting.

| Example | Result with `display=bilinear` |
| --- | --- |
| `sharpness=0` | Pure bilinear filtering, the softest image. |
| `sharpness=35` | Blends in 35% nearest-neighbor detail. |
| `sharpness=100` | Fully nearest-neighbor detail in the affected pass. Uneven pixel sizes become more visible. |

### `layout`

| Value | Starting view |
| --- | --- |
| `fulldex` | Enables FullDex and starts in single-screen mode with scene-specific layouts. The intro still shows both screens. |
| `single` | Shows one original DS screen at a time; FullDex is off. |
| `dual` | Shows both DS screens together, one large and one small; FullDex is off. |

Older files with `layout=wide` now use the FullDex single-screen layout. Replace that line with `layout=fulldex` and remove any `ui=original` line. FullDex handles screen proportions automatically.

Without a layout line, FullDex is off and both screens are shown. Change this line between `dual` and `fulldex` to
enable or disable FullDex without rebuilding. In FullDex, **Select + L** switches screens and
**Select + Triangle** toggles dual view during play.

## Audio and text entry

### `audio`

| Value | Result |
| --- | --- |
| `pcm` (default) | Uses the software mixer, which handles sample pitch and looping directly. |
| `sas` | Uses the PSP’s sceSasCore mixer. Falls back to PCM if initialization fails. |

There is no volume setting in this file.

### `keyboard`

| Setting | Result in FullDex |
| --- | --- |
| Omitted (default) | Uses Platinum’s in-game keyboard with automatic graphics acceleration. |
| `keyboard=software` | Keeps the in-game keyboard and uses CPU rendering. Try this if keys or characters draw incorrectly. |
| `keyboard=psp` | Opens the PSP system keyboard for naming. The available symbols can differ from Platinum’s keyboard. |

## Battles and trading

### `pokemon_animations`

| Value | Result |
| --- | --- |
| `on` (default) | Keeps Pokémon entry animations even when Battle Scene is Off. |
| `off` | With **Battle Scene → Off** in the game options, skips the Pokémon’s sprite animation and its wait when a battle starts, a Pokémon switches in or a Pokémon breaks out of a ball. Cries still play. |

If Battle Scene is On, both values keep the animations. Live wireless battles also keep their normal timing. This setting leaves ball effects and shiny sparkles alone.

### `trade_animation`

| Value | Result |
| --- | --- |
| `on` (default) | Plays the Pokémon exchange sequence. |
| `off` | Skips the exchange cutscene. The trade itself still runs. |

## Local multiplayer

### `adhoc`

| Setting | Result |
| --- | --- |
| `adhoc=off` | Disables local wireless play even with the WLAN switch on. |
| Omitted (default) or `adhoc=on` | Enables local multiplayer between compatible PSPs. Turn on the WLAN switch before entering a wireless activity. If the switch was off, turn it on and try again. |
| `adhoc=local1` | First PPSSPP instance in a two-instance test on one computer. Enable the built-in ad hoc server here. |
| `adhoc=local2` | Second PPSSPP instance in the same test. Leave its built-in server disabled. |

For the two test modes, use separate game folders, different MAC addresses, networking enabled and server address `127.0.0.1` on both instances. Use `on` on physical PSPs. This feature supports local PSP communication only. See the [ad hoc testing guide](ADHOC.md) for more details.

## Other builds

SoulSilver shares the display filters and audio settings. Local builds default to `fulldex`; pass `--layout dual` or set `layout=dual` for the standard two-screen view. The SoulSilver v1.0.70 ZIP uses `display=area` and `layout=fulldex`. Use `layout=single` for a single original view or `layout=fulldex` for the experimental widescreen field camera, menu layouts and battle controls. Integer scaling disables the wider camera. Select + L changes screens. Select + Triangle toggles the dual view. Platinum-specific animation options do not port those animations to SoulSilver. Enabling ad hoc does not unlock missing SoulSilver multiplayer applications.

The build script accepts `nearest`, `bilinear` and `integer` for `--display`. Set `area` or `dswide` in the configuration file.
