#!/usr/bin/env bash
# Evaluate the real Platinum object selection without requiring PSPSDK.
set -euo pipefail
app="$PWD/port/native-audio-app/Makefile"
cd "$1"
mkdir -p lib overlays
touch overlays/constructors.flags
printf 'keyboard-objects:\n\t@echo $(filter osk%%.o,$(OBJS))\n' > lib/build.mak
objects() {
    make --no-print-directory -s -f "$app" PSPSDK="$PWD" EXTRA_CFLAGS="$1" keyboard-objects
}
test "$(objects '-DPSPOKE_FULLDEX')" = osk.o
test "$(objects '-DPSP_NATIVE_SCRIPTED_INPUT -DPSPOKE_FULLDEX')" = osk_scripted.o
test "$(objects '-DPSPOKE_FULLDEX')" = osk.o

# Record the selected input header on each compile, without touching input.c.
touch input.c
cat >> lib/build.mak <<'MAKE'
input.o: input.c
	@echo $(or $(filter -DPSP_NATIVE_INPUT_SCRIPT=%,$(CFLAGS)),release) >> $@
MAKE
input_build() {
    make --no-print-directory -s -f "$app" PSPSDK="$PWD" EXTRA_CFLAGS="$1" input.o
}
input_build ''
input_build '-DPSP_NATIVE_SCRIPTED_INPUT -DPSP_NATIVE_INPUT_SCRIPT=a.h'
input_build '-DPSP_NATIVE_SCRIPTED_INPUT -DPSP_NATIVE_INPUT_SCRIPT=a.h'
input_build '-DPSP_NATIVE_SCRIPTED_INPUT -DPSP_NATIVE_INPUT_SCRIPT=b.h'
input_build ''
diff -u - input.o <<'EXPECTED'
release
-DPSP_NATIVE_INPUT_SCRIPT=a.h
-DPSP_NATIVE_INPUT_SCRIPT=b.h
release
EXPECTED

check_link="$(dirname "$app")/../../tests/keyboard-link.sh"
printf '[OSK] requested limit=%%d\n' >release.elf
printf '[OSK] scripted input: skipped\n' >scripted.elf
cat release.elf scripted.elf >mixed.elf
bash "$check_link" release.elf release
bash "$check_link" scripted.elf scripted
for wrong in scripted.elf mixed.elf; do
    if bash "$check_link" "$wrong" release 2>/dev/null; then exit 1; fi
done
