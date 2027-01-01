# GE 2D compositor library for the native app. Reuses the native-render-opt objects for
# everything except the frame/present code.
INCDIR = $(PSPDEV)/psp/include $(PSPDEV)/psp/sdk/include ../../native-probe/backing/include ../../native-graphics/alias-proof/include ../../native-probe/generated ../../native-graphics/libntr/include ../../../melon ../../native-render-opt
SHARED = ../../native-stack-render
RENDER_DEFINES = -DPSPOKE_SOULSILVER -DPSPOKE_FULLDEX -DPSPOKE_DIRECT_VRAM_STORES
# Keep the field command decoder and GE submission loops optimized on Allegrex.
RENDER_EXTRA += -O3
# Timing individual commands interrupts the animated title's fast decoder.
G3_HWPROF ?= 0
include $(SHARED)/renderer.mk

RENDER_CLEAN = window_adapter.o window_adapter.d
window_adapter.o: window_adapter.c native_window_rows.h
	$(PSPDEV)/bin/psp-gcc -O2 -G0 -std=gnu99 -DSDL_MAIN_HANDLED -DSDK_PORT -DSDK_X86 -DSDK_BUILD_PSP -DSDK_TS -DSDK_4M -DSDK_FINALROM -DNNS_FINALROM -ffunction-sections -fdata-sections -I../../soulsilver-native-core/include -I../../soulsilver-native-core/game-include -I../../native-probe/generated -I../../native-probe/libntrsystem/include -I../../native-graphics/libntr/include -MMD -MP -c $< -o $@

-include window_adapter.d
