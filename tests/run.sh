#!/usr/bin/env bash
# pspoke regression tests: build each game, audit the EBOOT against the PSP loader limits, then replay
# recorded scenarios in headless PPSSPP and check the game's own log. See tests/README.md.
#
#   tests/run.sh --platinum-rom P.nds --soulsilver-rom S.nds        # everything (about 25 minutes)
#   tests/run.sh --soulsilver-rom S.nds --quick                     # smoke scenarios only
#   tests/run.sh --soulsilver-rom S.nds --only qol-repel-yes,pc     # named scenarios
#   tests/run.sh --list                                             # scenario names
#   options: --skip-build (use the existing .work tree), PPSSPP_HEADLESS=/path/to/PPSSPPHeadless (emulator scenarios)
source "$(dirname "$0")/../scripts/phases.sh"
PLAT_ROM="${PLATINUM_ROM:-}"; SS_ROM="${SOULSILVER_ROM:-}"; PLAT_SAVE="${PLATINUM_SAVE:-}"; QUICK=0; ONLY=""; SKIP_BUILD=0; LIST=0; VERIFY=0
while [ $# -gt 0 ]; do case "$1" in
  --platinum-rom) PLAT_ROM="$2"; shift 2;;
  --soulsilver-rom) SS_ROM="$2"; shift 2;;
  --platinum-save) PLAT_SAVE="$2"; shift 2;;   # a copy of a save in the overworld (never modified); see tests/README.md
  --quick) QUICK=1; shift;;
  --only)
    [[ ${2:-} =~ ^[a-z0-9-]+(,[a-z0-9-]+)*$ ]] || die "--only requires comma-separated scenario names"
    ONLY=",$2,"; shift 2;;
  --verify-renderer) VERIFY=1; shift;;
  --skip-build) SKIP_BUILD=1; shift;;
  --list) LIST=1; shift;;
  *) die "unknown option $1 (see the top of tests/run.sh)";;
esac; done
PPSSPP="${PPSSPP_HEADLESS:-}"
OUT="$ROOT/.work/tests"; mkdir -p "$OUT"; SUMMARY="$OUT/summary.txt"; : > "$SUMMARY"
PASSED=0; FAILED=0; SKIPPED=0; RAN=","
result(){ # result PASS|FAIL NAME DETAIL
  if [ "$1" = SKIP ]; then SKIPPED=$((SKIPPED+1)); echo "    SKIP $2 $3"
  elif [ "$1" = PASS ]; then PASSED=$((PASSED+1)); printf '    \033[32mPASS\033[0m %-22s %s\n' "$2" "$3"; else FAILED=$((FAILED+1)); printf '    \033[31mFAIL\033[0m %-22s %s\n' "$2" "$3"; fi
  echo "$1 $2 $3" >> "$SUMMARY"; }
want(){ [ -z "$ONLY" ] || [[ "$ONLY" == *",$1,"* ]]; }
source "$ROOT/tests/replay-checks.sh"
# Only accept the directory reported by this invocation.
keep_run(){
  local r
  r=$(head -1 "$OUT/$1.probe.txt")
  rm -f "$OUT/$1.png"
  if [[ "$r" != "$2"/runs/2* || ! -f "$r/run.log" ]]; then
    result FAIL "$1" "missing run log"
    return 1
  fi
  cp -f "$r/run.log" "$OUT/$1.log"
  cp -f "$r/screen.png" "$OUT/$1.png" 2>/dev/null || true
  cat "$r"/memstick/PSP/GAME/*/native-memlog.txt >> "$OUT/$1.log" 2>/dev/null || true
  if [[ "${r##*/}" =~ ^[0-9]+T[0-9]+Z$ && "${r%/*}" = "$2/runs" ]]; then rm -rf "$r"; fi
}

### SoulSilver ###############################################################################################
P="$T/soulsilver-native-core/nitromain-perf"
SS_BUILT=""
# ss_build TAG MAKEVARS... : relink the app as a bounded test build (the shipping link, PSP_NATIVE_PROBE_FRAMES=0,
# ignores probe-frame-limit.txt). Diagnostic make variables (WARP_TO, GIVE_SPECIES, ...) are documented in the Makefile.
ss_build(){ local tag=$1; shift; [ "$SS_BUILT" = "$tag" ] && return
  printf '    %-28s' "relink soulsilver ($tag)"
  if (cd "$P" && rm -f frame.o main.o osk.o diag_*.o ss-native-main.elf ss-native-main.prx EBOOT.PBP PARAM.SFO \
      && make "${verify_link[@]}" PSP_NATIVE_PROBE_FRAMES=100000 PSP_NATIVE_PLAY=1 DEV=0 "$@") > "$OUT/build-soulsilver-$tag.log" 2>&1; then echo ok; SS_BUILT=$tag
  else echo "FAILED (see .work/tests/build-soulsilver-$tag.log)"; tail -5 "$OUT/build-soulsilver-$tag.log"; exit 1; fi; }
# ss_case NAME FIXTURE INPUT EXTRA_FRAMES CHECK... : replay INPUT from FIXTURE and stop EXTRA_FRAMES after its last event.
ss_case(){ local name=$1 fx=$2 in=$3 extra=$4; shift 4; want "$name" || return 0
  if [ -z "$SS_BUILT" ]; then ss_build default; fi
  local frames=$(( $(tail -1 "$P/$in" | awk '{print $1}') + extra ))
  (cd "$P" && python3 run_probe.py --rom "$SS_ROM" --ppsspp "$PPSSPP" --input-script "$in" --fixture "runs/fixtures/$fx.sav" \
     --frames "$frames" --seconds 600) > "$OUT/$name.probe.txt" 2>&1 || { result FAIL "$name" "probe failed, see $OUT/$name.probe.txt"; return 0; }
  keep_run "$name" "$P" || return 0; judge "$name" "$OUT/$name.log" "$@"; }
ss_group_wanted(){ for n in "$@"; do want "$n" && return 0; done; return 1; }

ss_tests(){
  mkdir -p "$P/runs/fixtures"; cp -f "$ROOT"/tests/fixtures/soulsilver/*.sav "$P/runs/fixtures/"
  cp -f "$ROOT/port/soulsilver-native-core/nitromain-perf/run_probe.py" "$P/"   # staged copy may predate fixes
  ss_case smoke            violet-center-postrod input-smoke-clean.txt 600 "log:[SS-AREA] loaded models="
  [ "$QUICK" = 1 ] && return
  ss_case pc               violet-center-postrod input-reg-pc.txt      600 overlay:14
  ss_case catch            route31-west          input-catch5.txt      900 overlay:12 "log:[SS-QOL] move buffs: Cut 60/100 Rock Smash 60/"
  ss_case easychat         violet-center-postrod input-easychat2.txt   600 overlay:102
  ss_case pokedex          violet-center-postrod input-dexmid2.txt     600 overlay:18
  ss_case apricorn         violet-center-postrod input-key3.txt        600 overlay:59
  ss_case vs-recorder      violet-center-postrod input-vsr3.txt        600 overlay:40
  ss_case trainer-card     violet-center-postrod input-tcE.txt         1100 overlay:51
  ss_case options          violet-center-postrod input-tc2.txt         1100 overlay:54
  ss_case options-confirm  violet-center-postrod input-fx-confirm.txt  120 overlay:54
  ss_case options-quit     violet-center-postrod input-fx-quit.txt     120 overlay:54
  ss_case options-b        violet-center-postrod input-fx-b.txt        120 overlay:54
  ss_case options-scene    violet-center-postrod input-fx-scene.txt    120 overlay:54
  ss_case options-nochange violet-center-postrod input-fx-nochange.txt 120 overlay:54
  ss_case options-after    violet-center-postrod input-fx-after.txt    120 overlay:54
  if ss_group_wanted geonet; then ss_build geonet WARP_TO=207,9,11
    ss_case geonet         violet-center-postrod input-geo3.txt        600 overlay:69 "log:downscaled 1024x512 -> 512x256" map:207; fi
  if ss_group_wanted gym-pryce; then ss_build pryce PARTY_LEVEL=100 TEACH_MOVES=0:85,0:53,0:94,0:247 NO_WILD=1
    ss_case gym-pryce      diag-mahogany-gym-pryce input-perfwp2.txt   120 overlay:12; fi
  # Mahogany Gym's first ice room: walk every direction for 90 s. Sliding on this ice called two untranslated
  # movement functions (sub_0205D240/sub_0205D2D0, [SS-MISSING]); Pryce's badge is required for the story.
  if ss_group_wanted ice-mahogany; then ss_build ice WARP_TO=397,4,19 NO_WILD=1
    ss_case ice-mahogany diag-azalea-saved input-icewalk.txt 100 map:397; fi
  # New Bark Town bedroom PC: the friend's letter exercises an unaligned graphics block header.
  if ss_group_wanted mailbox-letter; then ss_build mailbox-letter WARP_TO=64,6,5 NO_WILD=1
    PSP_NATIVE_INTERP=1 ss_case mailbox-letter violet-center-postrod input-mailbox-letter.txt 120 overlay:103 map:64; fi
  # Blackthorn Move Reminder with a Heart Scale: relearn a move. Its state handlers (overlay 68) were never translated.
  if ss_group_wanted move-reminder; then ss_build reminder WARP_TO=291,3,5 NO_WILD=1 SET_FLAGS=0x15E GIVE_ITEM_IDS=93:1
    ss_case move-reminder diag-azalea-saved input-reminder.txt 200 overlay:68 map:291; fi
  # Bag > Key Items (tapped in stylus mode) > Dowsing MCHN > Use: the radar on the touch screen (overlay 28) was untranslated.
  if ss_group_wanted dowsing; then ss_build dowse NO_WILD=1 GIVE_ITEM_IDS=471:1
    ss_case dowsing diag-azalea-saved input-dowsing.txt 200 overlay:28; fi
  # Battle Frontier: start a challenge and play through the first battle (Factory rents; the others use GIVE_PARTY).
  # Untranslated until 2026-11-11; the Factory and Hall then crashed in the decomp C's battle setup (NOTES.md 3.19).
  if ss_group_wanted frontier-factory; then ss_build ffactory WARP_TO=275,21,7
    ss_case frontier-factory diag-azalea-saved input-frontier-factory.txt 100 overlay:12 map:275; fi
  if ss_group_wanted frontier-tower; then ss_build ftower WARP_TO=265,15,7 GIVE_PARTY=445:100:337,248:100:242,376:100:309
    ss_case frontier-tower diag-azalea-saved input-frontier-tower.txt 100 overlay:12 map:265; fi
  if ss_group_wanted frontier-hall; then ss_build fhall WARP_TO=276,9,9 GIVE_PARTY=445:100:337,248:100:242,376:100:309
    ss_case frontier-hall diag-azalea-saved input-frontier-hall.txt 100 overlay:12 map:276; fi
  if ss_group_wanted frontier-castle; then ss_build fcastle WARP_TO=277,8,9 GIVE_PARTY=445:100:337,248:100:242,376:100:309
    ss_case frontier-castle diag-azalea-saved input-frontier-castle.txt 100 overlay:12 map:277; fi
  if ss_group_wanted frontier-arcade; then ss_build farcade WARP_TO=278,14,8 GIVE_PARTY=445:100:337,248:100:242,376:100:309
    ss_case frontier-arcade diag-azalea-saved input-frontier-arcade.txt 100 overlay:12 map:278; fi
  # SoulSilver features whose code was untranslated until 2026-11-11 (recipes recorded by an emulator agent).
  if ss_group_wanted feature-mail; then ss_build fmail GIVE_ITEM_IDS=137:1 OSK_AUTONAME=Abc
    ss_case feature-mail violet-center-postrod input-feature-mail.txt 120 overlay:56; fi
  if ss_group_wanted feature-mailbox; then ss_build fmailbox GIVE_ITEM_IDS=137:1 OSK_AUTONAME=Abc
    ss_case feature-mailbox violet-center-postrod input-feature-mailbox.txt 120 overlay:103; fi
  if ss_group_wanted feature-ball-capsule; then ss_build fball-capsule WARP_TO=169,8,16 CLEAR_FLAGS=0x27E GIVE_SEALS=1:3,2:2 GIVE_ITEM_IDS=434:1,137:1 OSK_AUTONAME=Abc
    ss_case feature-ball-capsule violet-center-postrod input-feature-ball-capsule.txt 120 overlay:57 map:169; fi
  if ss_group_wanted feature-photo-album; then ss_build fphoto-album WARP_TO=224,2,15 WARP2_TO=226,11,13 NO_WILD=1
    ss_case feature-photo-album violet-center-postrod input-feature-photo-album.txt 120 overlay:109 map:224; fi
  if ss_group_wanted feature-hall-of-fame; then ss_build fhall-of-fame SET_FLAGS=0x964 GIVE_HOF=1
    ss_case feature-hall-of-fame violet-center-postrod input-feature-hall-of-fame.txt 120 overlay:64; fi
  if ss_group_wanted feature-photo-studio; then ss_build fphoto-studio WARP_TO=199,21,7 WARP_AFTER=2000 WARP2_TO=199,2,50 CLEAR_FLAGS=0x1B8 NO_WILD=1
    ss_case feature-photo-studio violet-center-postrod input-feature-photo-studio.txt 120 overlay:41 map:199; fi
  if ss_group_wanted feature-pal-pad; then ss_build fpal-pad GIVE_ITEM_IDS=437:1 OSK_AUTONAME=Abc
    ss_case feature-pal-pad violet-center-postrod input-feature-pal-pad.txt 120 overlay:43; fi
  if ss_group_wanted feature-safari-areas; then ss_build fsafari-areas WARP_TO=173,9,7 WARP_AFTER=2000 SET_VARS=0x4057:7 NO_WILD=1
    ss_case feature-safari-areas violet-center-postrod input-feature-safari-areas.txt 120 overlay:108 map:173; fi
  if ss_group_wanted feature-safari-objects; then ss_build fsafari-objects WARP_TO=173,4,5 WARP_AFTER=2000 SET_VARS=0x4057:6 SAFARI_OBJ_LEVEL=5 NO_WILD=1
    ss_case feature-safari-objects violet-center-postrod input-feature-safari-objects.txt 120 overlay:108 map:173; fi
  if ss_group_wanted rocket-radio-tower; then ss_build rocket WARP_TO=186,16,7 NO_WILD=1
    ss_case rocket-radio-tower diag-radio-takeover input-rocket117-loop.txt 300 overlay:12 overlay:117 map:186; fi
  # Quality-of-life features (default build switches; these fail on a --no-trade-evos / --no-repel-prompt build).
  # The Bag also loads overlay 15. Verify the actual evolution task and its target species.
  if ss_group_wanted qol-friendship-evo; then ss_build ching GIVE_SPECIES=433 GIVE_LEVEL=10 GIVE_FRIENDSHIP=220 GIVE_ITEM_IDS=50:2 NO_WILD=1
    ss_case qol-friendship-evo diag-azalea-saved input-qol-ching.txt 120 "log:[DIAG] evolution started (target 358)"; fi
  if ss_group_wanted qol-trade-item-evo; then ss_build onix GIVE_SPECIES=95 GIVE_LEVEL=20 GIVE_ITEM_IDS=233:1 NO_WILD=1
    ss_case qol-trade-item-evo diag-azalea-saved input-qol-onix.txt  120 "log:[DIAG] evolution started (target 208)"; fi
  if ss_group_wanted qol-trade-level-evo; then ss_build kadabra GIVE_SPECIES=64 GIVE_LEVEL=35 GIVE_ITEM_IDS=50:2 NO_WILD=1
    ss_case qol-trade-level-evo diag-azalea-saved input-qol-kad.txt 120 "log:[DIAG] evolution started (target 65)"; fi
  if ss_group_wanted qol-repel-yes qol-repel-no; then ss_build repel REPEL_STEPS=3 REPEL_FULL=100 GIVE_ITEM_IDS=79:2 NO_WILD=1
    ss_case qol-repel-yes  diag-azalea-saved input-qol-repyes.txt     120 "log:SS-QOL] repel reuse YES: item 79 used, steps 100"
    ss_case qol-repel-no   diag-azalea-saved input-qol-repno.txt      120 "log:SS-QOL] repel reuse NO: item 79 kept"; fi
}

### Platinum #################################################################################################
A="$T/native-audio-app"
# plat_build TAG FRAMES [SCRIPT.h] [MAKEVARS...] : relink with a frame bound (Platinum reads no probe-frame-limit.txt;
# the bound is compiled in), optionally a scripted input header (tests/platinum/*.h) and diagnostic make variables
# such as WARP_TO=<map>,<x>,<z> (see port/native-audio-app/diag_warp.c).
plat_build(){ local tag=$1 frames=$2 script=${3:-}; shift 2; [ $# -gt 0 ] && shift; local cf="-DPSP_NATIVE_PROBE_FRAMES=$frames"
  [ -z "$script" ] || cf="$cf -DPSP_NATIVE_SCRIPTED_INPUT -DPSP_NATIVE_INPUT_SCRIPT=\\\"$ROOT/tests/platinum/$script\\\""
  platinum_flags "$cf"
  printf '    %-28s' "relink platinum ($tag)"
  if (cd "$A" && rm -f frame.o input.o overlay.o osk.o naming_osk.o main.o diag_warp.o native-app.elf native-app.prx EBOOT.PBP PARAM.SFO \
      && make DEV=0 "$@" "${app_flags[@]}" "${verify_link[@]}") > "$OUT/build-platinum-$tag.log" 2>&1; then echo ok
  else echo "FAILED (see .work/tests/build-platinum-$tag.log)"; tail -5 "$OUT/build-platinum-$tag.log"; exit 1; fi; }
# plat_case NAME FRAMES SCRIPT SAVE MAKEVARS... : relink, run, judge (the CHECKS are taken from PLAT_CHECKS).
plat_case(){ local name=$1 frames=$2 script=$3 save=$4; shift 4; want "$name" || return 0
  plat_build "$name" "$frames" "$script" "$@"
  if [ -n "$script" ] && ! bash "$ROOT/tests/keyboard-link.sh" "$A/native-app.elf" scripted; then
    result FAIL "$name" "wrong scripted keyboard"
    return 0
  fi
  (cd "$A" && python3 run_probe.py --rom "$PLAT_ROM" --ppsspp "$PPSSPP" --seconds 600 ${save:+--save "$save"}) > "$OUT/$name.probe.txt" 2>&1 || { result FAIL "$name" "probe failed, see $OUT/$name.probe.txt"; return 0; }
  keep_run "$name" "$A" || return 0; judge "$name" "$OUT/$name.log" "${PLAT_CHECKS[@]}"; }
plat_tests(){
  cp -f "$ROOT/port/native-audio-app/run_probe.py" "$A/"
  PLAT_CHECKS=("log:[AUDIO-SAS] ready: PCM")
  plat_case boot 1800 "" ""   # blank save: title, intro and the first prompt; 60 s of game time
  [ "$QUICK" = 1 ] && return
  # FullDex reserves exit for HOME. The old combo must reach the frame bound.
  PLAT_CHECKS=("no-quit")
  plat_case quit-combo 4000 quit-combo.h ""
  # SELECT+SQUARE toggles 2x fast-forward (VBlank deadlines at 120 Hz); the game must keep running to the bound.
  PLAT_CHECKS=("log:[FF] fast-forward on (2x)")
  plat_case fast-forward 2400 fast-forward.h ""
  # A new game on a blank save (newgame-warp.h; the name keyboard is skipped in scripted builds), then a warp into
  # weather whose particles store pointers in s64 work slots off ARM: snow at Snowpoint City (the size check said
  # s32 and asserted), sand on Route 228 (same check), ash on Route 227 (written as s32, read as s64: NULL read).
  PLAT_CHECKS=("map:165")
  plat_case weather-snow 13000 newgame-warp.h "" WARP_TO=165,379,234
  PLAT_CHECKS=("map:406")
  plat_case weather-sand 13000 newgame-warp.h "" WARP_TO=406,774,331
  PLAT_CHECKS=("map:403")
  plat_case weather-ash 13000 newgame-warp.h "" WARP_TO=403,740,302
  # Thunderstorm, forced (Route 212 South only gets it on some dates): its lightning task was allocated for ints and
  # wrote s64[8] past the block.
  PLAT_CHECKS=("map:371")
  plat_case weather-thunder 13500 newgame-warp.h "" WARP_TO=371,517,846 FORCE_WEATHER=4
  # Spear Pillar: Cyrus summons Dialga and Palkia, then Giratina (reported on hardware after the Mars/Jupiter battle).
  # The scene overflowed the 3D vertex chunk and turned on display capture, each of which exited the game.
  PLAT_CHECKS=("map:220" "script:4" "plat-overlay:100")
  plat_case spear-pillar 20000 spear-pillar.h "" WARP_TO=220,31,29,0 GIVE_MON=445:80 RUN_SCRIPT=4
  # MENU_CANCEL zero-extended through u32s (NOTES.md 3.16): Cancel in each of these menus used to crash or misfire.
  PLAT_CHECKS=("map:45" "log:[DIAG] give item 93 x1: added" "plat-overlay:84")
  plat_case bag-dial-cancel 12800 bag-dial-cancel.h "" WARP_TO=45,302,775 GIVE_ITEM=93:1
  PLAT_CHECKS=("log:[DIAG] give underground: 4 traps" "log:[DIAG] underground arrival at (232,88)" "plat-overlay:23" "log:[DIAG] Underground WM initialized")
  plat_case ug-trap-cancel 14600 ug-trap-cancel.h "" WARP_TO=45,302,775 UNDERGROUND=1 GIVE_UG=1 UG_POS=232,88
  plat_case ug-shops 15600 ug-shops.h "" WARP_TO=45,302,775 UNDERGROUND=1 GIVE_UG=1 UG_POS=232,88
  PLAT_CHECKS=("map:49")
  plat_case pc2f-confirm-cancel 13000 pc2f-confirm-cancel.h "" WARP_TO=49,12,5,0 GIVE_MON=25:50
  if [ -n "$PLAT_SAVE" ]; then
    # Oreburgh City south end into the Mine: the long conveyor belts have bounding boxes larger than the view,
    # which the box test used to cull at random. The screenshot at frame 2000 (about ten steps south) must still show them.
    PLAT_CHECKS=("log:[DIAG] warp done" "belts:2000")
    plat_case oreburgh-belts 2000 oreburgh-walk-south.h "$PLAT_SAVE" WARP_TO=45,302,775
    # Floaroma Town's south gate: its translucent arch and shade are submitted before the ground. Drawn in
    # submission order they came out as a solid black block (fixed by deferring translucent batches).
    PLAT_CHECKS=("map:426" "log:[DIAG] warp done")
    plat_case floaroma-gate 1940 floaroma-sign.h "$PLAT_SAVE" WARP_TO=426,171,663
    # Oreburgh City into the Underground the way the Explorer Kit does. It used to crash twice over: the wireless icon
    # palette is opened by a path that differs in case from the ROM's file name, then the WM wireless library aborted
    # (no DS radio on the PSP). Require successful WM initialization during entry and a clean frame-limit exit.
    PLAT_CHECKS=("log:[DIAG] entering the Underground" "plat-overlay:23" "log:[DIAG] Underground WM initialized")
    plat_case underground 5400 underground.h "$PLAT_SAVE" WARP_TO=45,302,775 UNDERGROUND=1
    # A double battle where every Pokemon is a Clefairy that knows only Sing. Sing's notes are polygon particles, whose
    # draw called the SDK port's MTX_Scale43_ stub and aborted, in any battle (fx_mtx_native.c is now linked).
    PLAT_CHECKS=("log:[DIAG] double battle vs trainer" "plat-overlay:16" "plat-overlay:12")
    plat_case sing-double 7000 double-sing.h "$PLAT_SAVE" DOUBLE_SING=1
    # Menus compared 32-bit values with the u64 MENU_CANCEL / MENU_NOTHING_CHOSEN, which is never equal on the PSP:
    # the relearner treated its CANCEL row as a move (bad move ID, assertion) and the start menu jumped to the Exit
    # entry's (void *)MENU_CANCEL "callback".
    # Replace a move in the staged party so even an early starter can relearn one.
    PLAT_CHECKS=("log:[DIAG] give item 93 x1: added" "plat-overlay:91")
    plat_case move-relearner 4100 move-relearner.h "$PLAT_SAVE" WARP_TO=129,8,5,0 GIVE_ITEM=93:1 TEACH_MOVE=0:19
    PLAT_CHECKS=("log:[AUDIO-SAS] ready: PCM")
    plat_case start-menu-exit 2200 start-menu-exit.h "$PLAT_SAVE"
    # Fly from Oreburgh to Jubilife. One frame of the take-off cut-in overflows the OAM buffer (132 of 124 sprites);
    # retail drops the extra sprites, the kept assert in render_oam.c crashed.
    PLAT_CHECKS=("log:[DIAG] teach move 19 to party slot 0" "log:[DIAG] all badges" "plat-overlay:80")
    plat_case fly 4400 fly.h "$PLAT_SAVE" WARP_TO=45,302,775 TEACH_MOVE=0:19 ALL_BADGES=1
  else
    for scenario in oreburgh-belts floaroma-gate underground sing-double move-relearner start-menu-exit fly; do
      if want "$scenario"; then result SKIP "$scenario" "needs --platinum-save"; fi
    done
  fi
}

# Verification archives never replace the shipping renderer.
verify_link=()
verify_renderer() {
  local renderer="$T/native-stack-render"
  if [ "$1" = soulsilver ]; then renderer="$T/soulsilver-native-assets/renderer"; fi
  verify_link=("RENDER_LIB=$renderer/libverify-render.a")
  make -C "$renderer" DEV=0 libverify-render.a
}

### main #####################################################################################################
if [ "$LIST" = 1 ]; then cat <<'EOF'
platinum:   boot (quick) quit-combo fast-forward weather-snow weather-sand weather-ash weather-thunder spear-pillar bag-dial-cancel ug-trap-cancel ug-shops pc2f-confirm-cancel oreburgh-belts floaroma-gate underground sing-double move-relearner
            start-menu-exit fly (need --platinum-save)
soulsilver: smoke (quick) pc catch easychat pokedex apricorn vs-recorder trainer-card options options-confirm options-quit
            options-b options-scene options-nochange options-after geonet gym-pryce ice-mahogany mailbox-letter move-reminder dowsing frontier-factory frontier-tower frontier-hall frontier-castle frontier-arcade feature-mail feature-mailbox feature-ball-capsule feature-photo-album feature-hall-of-fame feature-photo-studio feature-pal-pad feature-safari-areas feature-safari-objects rocket-radio-tower
            qol-friendship-evo qol-trade-item-evo qol-trade-level-evo qol-repel-yes qol-repel-no
EOF
exit 0; fi
[ -n "$PLAT_ROM$SS_ROM" ] || die "pass --platinum-rom and/or --soulsilver-rom (see tests/README.md)"
if [ "$VERIFY" = 1 ] && [ -z "$PPSSPP" ]; then die "--verify-renderer requires PPSSPP_HEADLESS"; fi
if [ -n "$PPSSPP" ]; then [ -x "$PPSSPP" ] || die "PPSSPP_HEADLESS=$PPSSPP is not an executable"; PPSSPP="$(cd "$(dirname "$PPSSPP")" && pwd)/$(basename "$PPSSPP")"
else echo "PPSSPP_HEADLESS is not set: building and auditing only (see tests/README.md for the emulator scenarios)"; fi
if [ -z "$PPSSPP" ] && [ "$SKIP_BUILD$QUICK$ONLY" != 00 ]; then
  die "--skip-build, --quick and --only require PPSSPP_HEADLESS"
fi
absolute_file(){
  [ -f "$1" ] || die "File not found: $1"
  printf '%s/%s\n' "$(cd "$(dirname "$1")" && pwd)" "$(basename "$1")"
}
if [ -n "$PLAT_SAVE" ]; then PLAT_SAVE=$(absolute_file "$PLAT_SAVE"); fi
for game in platinum soulsilver; do
  rom=$PLAT_ROM; [ $game = soulsilver ] && rom=$SS_ROM; [ -n "$rom" ] || continue
  rom=$(absolute_file "$rom")
  game_info "$game" || die "Unsupported game: $game"
  [ "$(sha1 "$rom")" = "$EXPECT" ] || die "Invalid $game ROM"
  if [ "$game" = platinum ]; then PLAT_ROM=$rom; app=$A
  else SS_ROM=$rom; app=$P; fi
  if [ "$SKIP_BUILD" = 1 ]; then
    [ -d "$app" ] && done_ "$game-game" || die "--skip-build requires an existing $game build"
    inputs=$(build_inputs)
    [ "$(cat "$WORK/.inputs" 2>/dev/null)" = "$inputs" ] || die "Sources changed. Run without --skip-build."
    result SKIP "build-$game" "--skip-build"
  elif "$ROOT/build.sh" $game --rom "$rom" > "$OUT/build-$game.log" 2>&1; then result PASS "build-$game" "EBOOT built, loader audit passed"
  else result FAIL "build-$game" "see .work/tests/build-$game.log"; tail -5 "$OUT/build-$game.log"; continue; fi
  if [ -z "$PPSSPP" ]; then result SKIP "replay-$game" "PPSSPP_HEADLESS unset"; continue; fi
  cp "$ROOT/dist/$game/$DIR/pspoke.cfg" "$app/pspoke.cfg"
  log "Replaying $game scenarios in headless PPSSPP"
  if [ "$VERIFY" = 1 ] && ! verify_renderer "$game" >"$OUT/verify-$game.log" 2>&1; then
    result FAIL "verify-$game" "see .work/tests/verify-$game.log"
  elif [ "$game" = platinum ]; then plat_tests
  else ss_tests; fi
  # Put the shipping link back so dist/ and .work hold what ./build.sh produces (fast: every phase is stamped).
  if ! "$ROOT/build.sh" "$game" --rom "$rom" > "$OUT/restore-$game.log" 2>&1; then
    result FAIL "restore-$game" "see .work/tests/restore-$game.log"
  elif [ "$game" = platinum ] && ! bash "$ROOT/tests/keyboard-link.sh" "$A/native-app.elf" release; then
    result FAIL "restore-$game" "scripted keyboard leaked into release"
  fi
done
if [ -n "$ONLY" ]; then
  IFS=, read -ra requested <<< "$ONLY"
  for name in "${requested[@]}"; do
    if [ -n "$name" ] && [[ "$RAN" != *",$name,"* ]]; then result FAIL "$name" "requested scenario did not run"; fi
  done
fi
if [ -n "$PPSSPP" ] && [ "$RAN" = "," ]; then result FAIL replay "no scenarios completed"; fi
echo; echo "$PASSED passed, $SKIPPED skipped, $FAILED failed (details: .work/tests/summary.txt, logs and screenshots in .work/tests/)"
[ "$FAILED" = 0 ]
