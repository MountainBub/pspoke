# FullDex Platinum experimental PSP ad hoc

Use two WLAN-capable PSPs with the same build and matching ad hoc channel settings. Turn WLAN on before launching. Use trusted nearby peers only. Traffic is unauthenticated. This is a local PSP protocol without DS interoperability or Nintendo Wi-Fi Connection.

## Installation

1. Back up your saves. Copy FullDexAdHoc to PSP/GAME/ on each Memory Stick alongside your regular installation.
2. Put your own US Rev 1 game dump named Platinum.nds beside EBOOT.PBP on each device. Start fresh or add disposable copies of two different trainers' Platinum.native.sav files. Keep the originals separate.
3. Local multiplayer is enabled by default. Set `adhoc=off` in `pspoke.cfg` to disable it. Restart after editing the file. You can turn WLAN on during play and retry without restarting.
4. Try a single battle first. At the Pokémon Center's upstairs local communication counter, select the same activity. Have one trainer lead and the other join. Keep both systems awake. Avoid trading anything valuable. Full battles, trade saves and recovery after a disconnect still need validation.
5. For Underground testing, complete the introductory events on both saves first. Enter the Underground on both devices and allow time for automatic discovery.

## Optional radio test

Copy RadioTest into PSP/GAME/ on both consoles. Create an empty host.txt beside its EBOOT.PBP on just one PSP. Start the test on both within a few seconds of each other. The screen may be blank. Wait for both to exit, then check the last line of each RadioTest/result.txt. A pass reads `finished tx=100 rx=100 bad=0`. No game or save is needed. If it fails, keep both logs and note each PSP model, firmware and channel setting.

## Developer notes

Run `bash tests/platinum/adhoc/build.sh` after preparing the Platinum build tree with the PSP SDK on PATH. The probe checks player IDs, lengths and sequence order in both directions. Normal PSP mode uses PDP port 27845 in group PLATINUM. For two PPSSPP instances on one machine only, use separate folders and MACs, adhoc=local1 and adhoc=local2 respectively, networking enabled, server address 127.0.0.1 and the built-in server enabled only on the first instance. These test modes use separate ports and broadcast routing to work around loopback addressing. They cannot validate hardware unicast.

## Trading in v1.0.3

Use the same build on both PSPs. Keep backups and use disposable save copies until both consoles have completed a trade and reloaded the result. The normal animation displays both DS screens side by side. Each console writes its latest cutscene progress to trade.log beside the EBOOT. If either console stops, keep both logs before trying another trade.

For a separate diagnostic run, set `trade_animation=off` in pspoke.cfg on both devices before launching. This skips the linked trade movie only. Party exchange, evolution and the normal save process still run. Restore `trade_animation=on` to see the movie again.

The developer replay in tests/platinum/adhoc/trade-animation.c uses two PPSSPP instances and local party members after trainer synchronization. It tests animation playback on a live link without exchanging Pokémon or testing save persistence.
