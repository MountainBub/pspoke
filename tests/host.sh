#!/usr/bin/env bash
# Host checks require no ROM, emulator or PSP compiler.
set -euo pipefail
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
for src in tests/platinum/*.cpp; do
  "${CXX:-c++}" -std=c++17 "$src" -o "$tmp/test"
  "$tmp/test"
  echo "PASS $src"
done
for mode in -UPSPOKE_FULLDEX -DPSPOKE_FULLDEX; do
  "${CC:-cc}" "$mode" tests/shared/config.c -o "$tmp/test"
  "$tmp/test"
  echo "PASS config $mode"
done
python3 tests/platinum/animation-loop.py
echo "PASS animation loop"

cp -R build.sh VERSION scripts tests "$tmp/"
cd "$tmp"
mkdir -p .work/tree/test_out dist/platinum/NativePlatinum
mkdir -p port
echo first > port/example.c
before=$(python3 scripts/build_inputs.py)
echo '# install-only edit' >>scripts/install.sh
test "$before" = "$(python3 scripts/build_inputs.py)"
echo second > port/example.c
test "$before" != "$(python3 scripts/build_inputs.py)"
echo "PASS source fingerprint"
if PPSSPP_HEADLESS='' bash tests/run.sh --skip-build --platinum-rom missing.nds >empty.log 2>&1; then
  echo "Unexpected pass with no build or emulator" >&2
  exit 1
fi
grep -q "require PPSSPP_HEADLESS" empty.log
! grep -q '^PASS ' .work/tests/summary.txt || exit 1
echo "PASS empty run rejected"
source scripts/common.sh
for alias in platinum platinum-wide fulldex; do
  game_info "$alias"
  test "$GAME/$DIR/$FILE" = platinum/NativePlatinum/Platinum
done
game_info soulsilver
test "$GAME/$DIR/$FILE" = soulsilver/NativeSoulSilver/SoulSilver
if game_info unknown; then exit 1; fi
echo "PASS game selection"

mkdir -p dist/releases dist/soulsilver-dev/NativeSoulSilver
touch dist/releases/keep
./build.sh clean
test -f dist/releases/keep
test ! -e dist/platinum
test ! -e dist/soulsilver-dev
test ! -e .work/tree
echo "PASS clean preserves archives"
