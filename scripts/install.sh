#!/usr/bin/env bash
# install.sh GAME[-dev] MEMSTICK [ROM] updates an existing install or installs with a ROM.
# Each game initializes a missing save on first boot.
source "$(dirname "$0")/common.sh"
target=${1:-}
MS=${2:-}
ROM=${3:-}
game_info "${target%-dev}" || die "usage: scripts/install.sh GAME[-dev] MEMSTICK [ROM]"
suffix=""
if [[ "$target" = *-dev ]]; then suffix=-dev; fi
[ -n "$MS" ] && [ -d "$MS/PSP/GAME" ] || die "Expected a PSP/GAME folder on the memory stick"
SRC="$ROOT/dist/$GAME$suffix/$DIR/EBOOT.PBP"
[ -f "$SRC" ] || die "Missing build: $SRC"
D="$MS/PSP/GAME/$DIR"
CFG="${SRC%/*}/pspoke.cfg"
[ -f "$CFG" ] || die "Missing build configuration: $CFG"
python3 "$ROOT/scripts/check_native_pbp.py" "$SRC" >/dev/null || die "Invalid EBOOT: $SRC"
for target in "$D/$FILE.nds" "$D/pspoke.cfg" "$D/EBOOT.PBP"; do
  [ ! -L "$target" ] && { [ ! -e "$target" ] || [ -f "$target" ]; } || die "Unexpected destination: $target"
done
if [ -f "$D/$FILE.nds" ] && [ "$(sha1 "$D/$FILE.nds")" != "$EXPECT" ]; then
  die "Existing ROM is invalid. Back it up and remove it before installing."
fi
if [ -n "$ROM" ] && [ "$ROM" != "$D/$FILE.nds" ]; then
  [ -f "$ROM" ] || die "ROM not found: $ROM"
  [ "$(sha1 "$ROM")" = "$EXPECT" ] || die "Incorrect ROM for $FILE"
elif [ ! -f "$D/$FILE.nds" ]; then
  die "Pass a valid ROM as the third argument"
fi
mkdir -p "$D"
tmp=$(mktemp -d "$D/.install.XXXXXX")
trap 'rm -rf "$tmp"' EXIT
cp "$SRC" "$tmp/EBOOT.PBP"
if [ ! -f "$D/pspoke.cfg" ]; then cp "$CFG" "$tmp/pspoke.cfg"; fi
if [ ! -f "$D/$FILE.nds" ]; then
  cp "$ROM" "$tmp/$FILE.nds"
fi
for file in "$FILE.nds" pspoke.cfg EBOOT.PBP; do
  if [ -f "$tmp/$file" ]; then mv -f "$tmp/$file" "$D/$file"; fi
done
sync
log "Installed to $D"
