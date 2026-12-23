#!/usr/bin/env bash
# platinum.sh ROM DEV : build Pokémon Platinum for PSP from pinned upstream sources + pspoke port code + your ROM.
source "$(dirname "$0")/phases.sh"
ROM="$1"; DEV="${2:-0}"
phase_base; fill_rom PLATINUM_ROM "$ROM"; phase_generated; refresh_runtime; phase_services; phase_libraries

if ! done_ platinum-game; then
  log "Compiling Platinum (1023 source files; this takes a few minutes)"
  O="$T/native-audio-app/overlays"
  step ov-generate  bash -c "cd '$O' && python3 generate.py"
  step ov-build     bash -c "cd '$O' && python3 build.py"
  step qol-patch    bash -c "cd '$O/source' && patch -p1 -s < '$ROOT/patches/platinum/qol-overlay-sources.patch'"
  qol_header
  step qol-rebuild  bash -c "cd '$O' && python3 rebuild_obj.py text.c applications/bag/main.c game_options.c item.c overlay006/repel_step_update.c pokemon.c move_table.c applications/pokemon_summary_screen/main.c battle_sub_menus/battle_party.c"
  step ov-internal  bash -c "cd '$O' && python3 internal.py && cp -f libplatinum-overlays.a libplatinum-overlays.a.base"
  step ov-link      bash -c "cd '$O' && python3 gen-link.py"
  # The weakened fx matrix stubs give way to fx_mtx_native.o (battle particles call MTX_Scale43_), as in soulsilver.sh.
  step g3stack      bash -c "cd '$T/native-audio-app' && cp -f libsdk-filtered.a.base libsdk-filtered.a && python3 sdk-g3stack/rebuild.py && psp-objcopy --weaken-symbol=MTX_Copy33To43_ --weaken-symbol=MTX_Copy33To44_ --weaken-symbol=MTX_Copy43To44_ --weaken-symbol=MTX_Scale33_ --weaken-symbol=MTX_Scale43_ --weaken-symbol=MTX_Scale44_ --weaken-symbol=MTX_Transpose33_ --weaken-symbol=MTX_Transpose43_ --weaken-symbol=MTX_Transpose44_ libsdk-filtered.a"
  step tex-redirect bash -c "cd '$T/native-audio-app' && python3 opttex_redirect.py"
  mark platinum-game
fi

# The quality-of-life switches only touch these game files: rebuild them every time so a changed
# --no-* flag takes effect without a clean build.
qol_header
step qol-rebuild  bash -c "cd '$T/native-audio-app/overlays' && python3 rebuild_obj.py text.c applications/bag/main.c game_options.c item.c overlay006/repel_step_update.c pokemon.c move_table.c applications/pokemon_summary_screen/main.c battle_sub_menus/battle_party.c"
log "Linking Platinum EBOOT (DEV=$DEV)"
R="$T/native-stack-render"; A="$T/native-audio-app"
# Rebuild both variants from pristine generated files when switching targets.
O="$A/overlays"
variant=platinum
render_flags=()
app_flags=()
folder=NativePlatinum
title="Platinum (pspoke)"
if [ "${PSPOKE_FULLDEX:-0}" = 1 ]; then
  render_flags=("RENDER_EXTRA=${RENDER_EXTRA:-} -DPSPOKE_FULLDEX")
  app_flags=("EXTRA_CFLAGS=${EXTRA_CFLAGS:-} -DPSPOKE_FULLDEX")
  variant=fulldex
  step fulldex-g2d python3 "$ROOT/scripts/fulldex-g2d.py" "$T"
  app_flags+=("G2D_OBJS=fulldex_Animation.o fulldex_NAN.o fulldex_NOB.o fulldex_NCG.o")
  folder=FullDexPlatinum
  title="FullDex Platinum (PSP)"
fi
# Restore every file touched by the previous layout before applying another.
# Source names in the overlay build use "__" in place of "/".
if [ "$variant" != platinum ] || done_ wide || done_ fulldex; then
  mkdir -p "$O/standard"
  files=()
  # FullDex covers both files modified by older widescreen builds.
  while read -r file; do
    [ -f "$O/standard/$file" ] || cp "$O/source/$file" "$O/standard/"
    cp "$O/standard/$file" "$O/source/"
    files+=("${file//__//}")
  done < <(sed -n 's|^+++ b/||p' "$ROOT/patches/platinum/fulldex.patch" | sort -u)
  if [ "$variant" = fulldex ]; then
    mark fulldex
    step layout-patch patch -d "$O/source" -p1 -i "$ROOT/patches/platinum/fulldex.patch"
  fi
  sed "s|@PSPDEV@|$PSPDEV|g" "$ROOT/port/native-audio-app/overlays/rebuild_obj.py" > "$O/rebuild_obj.py"
  step layout-rebuild python3 "$O/rebuild_obj.py" "${files[@]}"
  rm -f "$WORK/.stamp-wide"
  if [ "$variant" != fulldex ]; then rm -f "$WORK/.stamp-fulldex"; fi
fi
cp -f "$T/native-render-opt/native_gpu.o" "$T/native-render-opt/GPU2D_Soft.o" "$R/"
rm -f "$R"/{render-gu2d,g3_backend,frontend,g3_handler}.o "$R/libnative-render-gu2d.a"
step plat-renderer make -C "$R" DEV="$DEV" "${render_flags[@]}"
# Refresh objects with layout-specific diagnostics when switching builds.
cp -f "$ROOT/port/native-audio-app/"{input,main,memprobe,osk,frame}.c "$A/"
cp -f "$ROOT/port/native-audio-app/overlays/overlay.c" "$A/overlays/"
cp -f "$ROOT/port/native-audio-app/services/"romfs.c "$A/services/"
rm -f "$A"/{frame,gameprof,input,main,memprobe,overlay,romfs}.o "$A/EBOOT.PBP" "$A/native-app.elf" "$A/PARAM.SFO"
step plat-app      make -C "$A" PSP_EBOOT_TITLE="$title" "${app_flags[@]}" DEV="$DEV" $(art_args platinum "$A")
OUT=$(dist_dir "$variant" "$DEV" "$folder"); mkdir -p "$OUT"; cp -f "$A/EBOOT.PBP" "$OUT/EBOOT.PBP"; printf 'display=%s\nlayout=%s\n' "${PSPOKE_DISPLAY:-nearest}" "${PSPOKE_LAYOUT:-dual}" > "$OUT/pspoke.cfg"
if [ "$variant" = fulldex ]; then
  printf 'adhoc=on\npokemon_animations=on\n' >> "$OUT/pspoke.cfg"
fi
python3 "$ROOT/scripts/check_native_pbp.py" "$OUT/EBOOT.PBP" > "$LOGS/audit-$variant.json" || die "EBOOT failed the PSP loader check (see $LOGS/audit-$variant.json)"
log "Done: $OUT/EBOOT.PBP"
