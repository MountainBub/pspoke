#!/usr/bin/env bash
# Run after preparing the Platinum build tree with scripts/platinum.sh.
set -eu
cd "$(dirname "$0")/../../.."
root=$PWD
app=.work/tree/test_out/native-audio-app
mkdir -p dist/adhoc/RadioTest
cd "$app"
make -f Makefile -f - radio.pbp PSP_EBOOT_SFO=radio.sfo \
  OBJS="radio_test.o radio_wm.o" TARGET=radio_test PSP_EBOOT=radio.pbp \
  PSP_EBOOT_TITLE="Platinum local test" \
  LIBS="-lpsputility -lpspwlan -lpspnet_adhocctl -lpspnet_adhoc -lpspnet" ROOT="$root" <<'MAKE'
radio_test.o: $(ROOT)/tests/platinum/adhoc/radio_test.c
	$(CC) $(CFLAGS) -c $< -o $@
radio_wm.o: $(ROOT)/port/native-audio-app/services/wm.c $(ROOT)/tests/platinum/adhoc/build.sh $(ROOT)/port/native-audio-app/services/adhoc.h $(ROOT)/port/native-audio-app/services/pdp_transport.h $(ROOT)/port/native-audio-app/services/wm_queue.h
	$(CC) $(CFLAGS) -c $< -o $@
MAKE
cp radio.pbp "$root/dist/adhoc/RadioTest/EBOOT.PBP"
printf 'adhoc=on\n' > "$root/dist/adhoc/RadioTest/pspoke.cfg"
