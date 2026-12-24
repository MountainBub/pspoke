#!/usr/bin/env bash
# Run locally with your own Platinum ROM. Both builds use the same checkout and art.
set -euo pipefail
cd "$(dirname "$0")/../.."
rom=${1:?Pass the path to the US Rev 1 Platinum ROM}
out=dist/platinum/NativePlatinum
tmp=$(mktemp -d)
trap 'rm -f "$tmp/EBOOT.PBP" "$tmp/pspoke.cfg"; rmdir "$tmp"' EXIT
unset PSPOKE_LAYOUT PSPOKE_DISPLAY
./build.sh fulldex --rom "$rom"
cp "$out/EBOOT.PBP" "$out/pspoke.cfg" "$tmp/"
./build.sh platinum --rom "$rom"
grep -qx 'layout=fulldex' "$out/pspoke.cfg"
grep -qx 'display=area' "$out/pspoke.cfg"
cmp "$tmp/EBOOT.PBP" "$out/EBOOT.PBP"
cmp "$tmp/pspoke.cfg" "$out/pspoke.cfg"
echo "Platinum EBOOT and configuration match the FullDex alias byte for byte."
