#!/usr/bin/env bash
# Host checks require no ROM, emulator or PSP compiler.
set -euo pipefail
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
flags=(-Wall -Wextra -Werror=format -Werror=return-type)
# Compile the state-changing WM entry points against host radio stubs.
sed -n -E '/^static void stop\(/,/^}/p; /^WMErrCode WM_(SetEntry|StartParent|Reset|SetMPDataToPortEx)\(/,/^}/p' \
    port/native-audio-app/services/wm.c > "$tmp/wm-requests.inc"
touch "$tmp"/{pspnet,pspnet_adhoc,pspnet_adhocctl,psputility_netmodules,pspwlan}.h
case "${1:-}" in
  --analyze)
    # GCC only. Compile the actual adapters with the same SDK stubs as the tests.
    mkdir -p "$tmp/nitro"
    touch "$tmp"/{pspkernel,nitro,pspiofilemgr,nitro/fs,nitro/card}.h
    for unit in save-create save-resume wm-queue wm-requests pdp-transport rom-uncached rom-cache config; do
      "${CC:-gcc}" "${flags[@]}" -std=c99 -fanalyzer -Werror -I"$tmp" \
        -c "tests/shared/$unit.c" -o "$tmp/$unit.o"
      echo "PASS analyzer $unit"
    done
    exit 0 ;;
  --sanitize) flags+=(-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer) ;;
  "") ;;
  *) echo "Usage: bash tests/host.sh [--sanitize|--analyze]" >&2; exit 2 ;;
esac
check_memlog() {
  local compiler=$1 language=$2 standard=$3
  local fixture=tests/shared/memlog-format.c
  local args=(-x "$language" "-std=$standard" -fsyntax-only -Werror=format)
  "$compiler" "${args[@]}" "$fixture"
  if LC_ALL=C "$compiler" "${args[@]}" -DBAD_LOG_ARGUMENT "$fixture" 2>"$tmp/memlog.err"; then
    echo "Expected $language compiler to reject the mismatched PSPNativeMemLog argument" >&2
    exit 1
  fi
  grep -q 'error: .*format' "$tmp/memlog.err" || { cat "$tmp/memlog.err" >&2; exit 1; }
  echo "PASS PSPNativeMemLog format check ($language)"
}
check_memlog "${CC:-cc}" c c99
check_memlog "${CXX:-c++}" c++ c++17

for src in tests/shared/*.cpp tests/platinum/*.cpp; do
  "${CXX:-c++}" "${flags[@]}" -std=c++17 "$src" -o "$tmp/test"
  "$tmp/test"
  echo "PASS $src"
done
"${CXX:-c++}" "${flags[@]}" -std=c++17 -DPSPOKE_SOULSILVER tests/platinum/fulldex-layout.cpp -o "$tmp/test"
"$tmp/test"
echo "PASS SoulSilver layout and display capture"
touch "$tmp/pspkernel.h" "$tmp/nitro.h" "$tmp/pspiofilemgr.h"
mkdir -p "$tmp/nitro"
touch "$tmp/nitro/fs.h" "$tmp/nitro/card.h"
for test in save-create save-resume wm-queue wm-requests pdp-transport rom-uncached; do
  "${CC:-cc}" "${flags[@]}" -std=c99 -I"$tmp" "tests/shared/$test.c" -o "$tmp/test"
  (cd "$tmp" && ./test)
  echo "PASS $test"
done
bash tests/shared/keyboard-build.sh "$tmp"
echo "PASS scripted keyboard isolation"
"${CC:-cc}" "${flags[@]}" -I"$tmp" tests/shared/rom-cache.c -o "$tmp/test"
"$tmp/test"
echo "PASS shared ROM cache"
"${CC:-cc}" "${flags[@]}" -std=c99 tests/shared/translated-memory.c -o "$tmp/test"
"$tmp/test"
echo "PASS translated VRAM writes"
"${CC:-cc}" "${flags[@]}" -std=c99 -O2 tests/shared/vram-pages.c -o "$tmp/test"
"$tmp/test"
echo "PASS VRAM page generations and copy wrappers"
bash tests/shared/replay-checks.sh "$tmp"
echo "PASS replay verdicts"
python3 -B tests/shared/checkpoint-test.py "$tmp" > "$tmp/checkpoints.log"
echo "PASS visual checkpoints and performance limits"
python3 -B tests/shared/translated-stores.py
echo "PASS translated store selection"
for mode in -UPSPOKE_FULLDEX -DPSPOKE_FULLDEX; do
  "${CC:-cc}" "${flags[@]}" "$mode" tests/shared/config.c -o "$tmp/test"
  "$tmp/test"
  echo "PASS config $mode"
done
python3 tests/platinum/animation-loop.py "${flags[@]}"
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
