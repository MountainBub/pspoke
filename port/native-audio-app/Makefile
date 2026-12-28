TARGET = native-app
OBJS = fulldex_sas_out.o vram_dirty.o stackprobe.o ctrdg_absent.o search_disabled.o wm.o fx_mtx_native.o cadence.o sdl_threads.o power.o audio_bank.o audio_loader.o audio_out.o audio_backend.o audio_seq.o audio_exchannel.o audio_channel.o audio_engine.o mic_pm.o os_sync.o offline.o gx_dma.o frame.o owner_lock.o threads.o alarms.o overlay.o main.o config.o platform.o input.o romfs.o backup.o backing.o graphics_registers.o trainer_ai.o mi_memory.o mi_dma.o memprobe.o osk.o naming_osk.o
INCDIR = ../native-audio-probe/include overlays/include ../native-graphics/libntr/libraries/mi/src ../native-backup-probe/include ../native-fonts/include ../native-input/include ../native-startup/include ../native-probe/backing/include ../native-graphics/alias-proof/include ../native-probe/generated ../native-probe/pokeplatinum/include ../native-probe/libntrsystem/include ../native-graphics/libntr/include
CFLAGS = -DPM_KEEP_ASSERTS -O2 -G0 -std=gnu99 -DSDL_MAIN_HANDLED -DSDK_PORT -DSDK_X86 -DSDK_BUILD_PSP -DSDK_VERSION_MAJOR=4 -DSDK_TS -DSDK_4M -DSDK_FINALROM -DNNS_FINALROM -DPOKEPLATINUM_GENERATED_ENUM -ffunction-sections -fdata-sections -include ../native-probe/pokeplatinum/include/pch/global_pch.h
# printf is invisible on real hardware, so every build that goes on a card
# mirrors its log to native-memlog.txt next to the EBOOT.
CFLAGS += -DPSP_NATIVE_MEMLOG=1
# DEV=1: on-screen fps counter plus timing/profiling lines in native-memlog.txt (for development).
# Normal builds (DEV=0) have neither; errors are still logged.
DEV ?= 0
ifeq ($(DEV),1)
CFLAGS += -DPSP_NATIVE_DEV
GAME_PROF ?= 1
endif
CFLAGS += $(EXTRA_CFLAGS)
CXXFLAGS = $(CFLAGS) -fno-exceptions -fno-rtti
RENDER_LIB ?= ../native-stack-render/libnative-render-gu2d.a
LIBS = $(RENDER_LIB) $(G2D_OBJS) -Wl,--start-group overlays/libplatinum-overlays.a overlays/libinternal-overlays.a ../native-probe/libnetwork-probe.a libsdk-filtered.a -Wl,--end-group -lstdc++ -lpsputility -lpsprtc -lpspwlan -lpspnet_adhocctl -lpspnet_adhoc -lpspnet -lpspgu -lpsppower -lpspaudio -lpspsascore -lpspdebug -lpthread -lm
LDFLAGS = -Wl,--gc-sections,-Map,native-app.map
ifneq ($(filter -DPSPOKE_FULLDEX,$(EXTRA_CFLAGS)),)
LDFLAGS += -Wl,--wrap=abort
endif
ifneq ($(filter -DPSPOKE_FULLDEX,$(EXTRA_CFLAGS)),)
ifeq ($(DEV)$(GAME_PROF),0)
CFLAGS += -DFULLDEX_RIDE_MAPS
LDFLAGS += -Wl,--wrap=LandDataManager_Tick,--wrap=LandDataManager_RenderLoadedMaps,--wrap=NARC_ReadFile
endif
endif
BUILD_PRX = 1
PSP_LARGE_MEMORY = 1
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = Platinum (pspoke)
# TEST ONLY: QOL_TEST=<mode> links qol_test.o (Repel_UpdateSteps wrap, see qol_test.c).
ifneq ($(QOL_TEST),)
OBJS += qol_test.o
CFLAGS += -DPSP_NATIVE_QOL_TEST_MODE=$(QOL_TEST)
endif
# TEST ONLY: WARP_TO=<mapHeaderId>,<x>,<z>[,<dir>] links diag_warp.o (FieldTask_Run wrap, see diag_warp.c).
ifneq ($(WARP_TO),)
OBJS += diag_warp.o
CFLAGS += -DWARP_TO=\"$(WARP_TO)\"
endif
# TEST ONLY: DOUBLE_SING=1 links diag_double.o (a double battle where every Pokemon is a Clefairy with only Sing).
ifneq ($(DOUBLE_SING),)
OBJS += diag_double.o
LDFLAGS += -Wl,--wrap=Trainer_Encounter,--wrap=FieldTask_Run
endif
# TEST ONLY: GIVE_ITEM=<itemId>:<count> (with WARP_TO) adds an item to the bag as the warp starts (see diag_warp.c).
ifneq ($(GIVE_ITEM),)
CFLAGS += -DGIVE_ITEM=\"$(GIVE_ITEM)\"
endif
# TEST ONLY: GIVE_MON=<species>:<level> (with WARP_TO) adds a Pokemon to the party, see diag_warp.c.
ifneq ($(GIVE_MON),)
CFLAGS += -DGIVE_MON=\"$(GIVE_MON)\"
endif
# TEST ONLY: RUN_SCRIPT=<id> (with WARP_TO) starts that map script after the warp, see diag_warp.c.
ifneq ($(RUN_SCRIPT),)
CFLAGS += -DRUN_SCRIPT=$(RUN_SCRIPT)
endif
# TEST ONLY: FORCE_WEATHER=<id> (with WARP_TO) forces every map's weather, see diag_warp.c.
ifneq ($(FORCE_WEATHER),)
CFLAGS += -DFORCE_WEATHER=$(FORCE_WEATHER)
LDFLAGS += -Wl,--wrap=FieldSystem_GetWeather
endif
# TEST ONLY: TEACH_MOVE=<partySlot>:<moveId> and ALL_BADGES=1 (with WARP_TO), see diag_warp.c.
ifneq ($(TEACH_MOVE),)
CFLAGS += -DTEACH_MOVE=\"$(TEACH_MOVE)\"
endif
ifneq ($(ALL_BADGES),)
CFLAGS += -DALL_BADGES
endif
# TEST ONLY: GIVE_UG=1 (with WARP_TO) adds Underground traps and spheres; UG_POS=<x>,<z> (with UNDERGROUND=1) sets the
# Underground arrival tile (see diag_warp.c).
ifneq ($(GIVE_UG),)
CFLAGS += -DGIVE_UG
endif
ifneq ($(UG_POS),)
CFLAGS += -DUG_POS=\"$(UG_POS)\"
endif
# TEST ONLY: UNDERGROUND=1 (with WARP_TO) then enters the Underground like the Explorer Kit (see diag_warp.c).
ifneq ($(UNDERGROUND),)
CFLAGS += -DWARP_UNDERGROUND
LDFLAGS += -Wl,--wrap=WM_SetIndCallback
endif
# PSP_NATIVE_GAME_PROF: coarse game-thread CPU buckets + allocator counters ([GPROF] card-log lines
# every 600 frames). On with DEV=1, or `make GAME_PROF=1` (adds the define, gameprof.o and the wraps).
ifneq ($(GAME_PROF),)
OBJS += gameprof.o
CFLAGS += -DPSP_NATIVE_GAME_PROF
LDFLAGS += -Wl,--wrap=ApplicationManager_Exec,--wrap=CommSys_Update,--wrap=SysTaskManager_ExecuteTasks,--wrap=LandDataManager_RenderLoadedMaps,--wrap=MapPropManager_Render2,--wrap=FieldEffectManager_Render,--wrap=OverworldAnimManagerList_Render,--wrap=BillboardLists_Draw,--wrap=SoundSystem_Tick,--wrap=sub_020241CC,--wrap=ReadKeypadAndTouchpad
LDFLAGS += -Wl,--wrap=malloc,--wrap=free,--wrap=memalign,--wrap=realloc,--wrap=calloc
endif
PSPSDK = $(shell psp-config --pspsdk-path)
# Own game ID in PARAM.SFO (PSPSDK defaults to UCJS10041, shared with lots of homebrew; custom firmware
# applies per-game settings by this ID).
SFOFLAGS += -s DISC_ID=NATP00001
# The headless keyboard automatically cancels. Never reuse it in a release.
ifneq ($(filter -DPSP_NATIVE_SCRIPTED_INPUT%,$(CFLAGS)),)
OBJS := $(patsubst osk.o,osk_scripted.o,$(OBJS))
endif
include $(PSPSDK)/lib/build.mak
# Track only the objects compiled here. The SDK also links prebuilt objects.
CFLAGS += -MMD -MP
EXTRA_CLEAN += $(OBJS:.o=.d)
-include $(OBJS:.o=.d)
osk_scripted.o: osk.c
	$(CC) $(CFLAGS) -c $< -o $@
romfs.o: services/romfs.c
	$(CC) $(CFLAGS) -c $< -o $@
backup.o: ../native-backup-probe/backup.c
	$(CC) $(CFLAGS) -c $< -o $@
backing.o: ../native-probe/backing/native-backing.o
	/bin/cp -f $< $@
graphics_registers.o: ../native-graphics/alias-proof/graphics_registers.o
	/bin/cp -f $< $@
trainer_ai.o: ../native-core-proof/trainer_ai.o
	/bin/cp -f $< $@
mi_memory.o: ../native-memory-probe/mi_memory.c
	$(CC) $(CFLAGS) -c $< -o $@
mi_dma.o: services/mi_dma.c
	$(CC) $(CFLAGS) -c $< -o $@

overlay.o: overlays/overlay.c overlays/ranges.h
	$(CC) $(CFLAGS) -c $< -o $@
LDFLAGS := $(subst $(PSPSDK)/lib/linkfile.prx,overlays/linkfile.prx,$(LDFLAGS)) $(shell cat overlays/constructors.flags)

threads.o: ../native-threads/threads.o
	/bin/cp -f $< $@
alarms.o: ../native-alarms/alarms.o
	/bin/cp -f $< $@

owner_lock.o: services/owner_lock.c
	$(CC) $(CFLAGS) -c $< -o $@

offline.o: ../native-offline/offline.o
	/bin/cp -f $< $@
gx_dma.o: services/gx_dma.c
	$(CC) $(CFLAGS) -c $< -o $@

audio_bank.o: ../native-audio-sound/audio_bank.o
	/bin/cp -f $< $@

audio_loader.o: ../native-audio-sound/audio_loader.o
	/bin/cp -f $< $@

audio_out.o: ../native-audio-sound/audio_out.o
	/bin/cp -f $< $@

audio_backend.o: ../native-audio-sound/audio_backend.o
	/bin/cp -f $< $@

audio_seq.o: ../native-audio-sound/audio_seq.o
	/bin/cp -f $< $@

audio_exchannel.o: ../native-audio-sound/audio_exchannel.o
	/bin/cp -f $< $@

audio_channel.o: ../native-audio-sound/audio_channel.o
	/bin/cp -f $< $@

audio_engine.o: ../native-audio-sound/audio_engine.o
	/bin/cp -f $< $@
fulldex_sas_out.o: ../native-audio-sound/sas_out.c ../shared/config.h
	$(CC) $(CFLAGS) -DPSP_NATIVE_SAS -c $< -o $@

mic_pm.o: ../native-audio-sound/mic_pm.o
	/bin/cp -f $< $@

os_sync.o: ../native-audio-sound/os_sync.o
	/bin/cp -f $< $@

power.o: services/power.c
	$(CC) $(CFLAGS) -c $< -o $@

sdl_threads.o: ../native-sdl-thread/sdl_threads.o
	/bin/cp -f $< $@

cadence.o: ../native-cadence/cadence.o
	/bin/cp -f $< $@

$(TARGET).elf: | Makefile overlays/libplatinum-overlays.a overlays/libinternal-overlays.a $(RENDER_LIB)

# Static firmware-format audit catches the retail 80020148 section-bound failure.
.PHONY: check-native-format PARAM.SFO
all: check-native-format
check-native-format: EBOOT.PBP
	python3 ../../tools/check_native_pbp.py EBOOT.PBP

ctrdg_absent.o: services/ctrdg_absent.c
	$(CC) $(CFLAGS) -c $< -o $@
search_disabled.o: services/search_disabled.c
	$(CC) $(CFLAGS) -c $< -o $@
ss_wm.o: services/wm.c services/wm_queue.h services/adhoc.h services/pdp_transport.h ../shared/config.h
	$(CC) $(CFLAGS) -DPSPOKE_SOULSILVER -c $< -o $@
wm.o: services/wm.c services/wm_queue.h services/adhoc.h services/pdp_transport.h ../shared/config.h
	$(CC) $(CFLAGS) -c $< -o $@
# C versions of the SDK-port fx matrix stubs (shared with SoulSilver; scripts/platinum.sh weakens the archive copies).
fx_mtx_native.o: ../soulsilver-native-core/nitromain-perf/fx_mtx_native.c
	$(CC) $(CFLAGS) -c $< -o $@
LDFLAGS += -Wl,--wrap=G3X_GetClipMtx -Wl,--wrap=ApplicationManager_New -Wl,--wrap=CTRDG_Init,--wrap=CommManager_InitializeSearchParty,--wrap=CommManager_GetAvailableConnections
ifneq ($(QOL_TEST),)
LDFLAGS += -Wl,--wrap=Repel_UpdateSteps
endif
ifneq ($(WARP_TO),)
LDFLAGS += -Wl,--wrap=FieldTask_Run
endif

APP_EXTRA_OBJECTS := $(patsubst services/%.c,%.o,$(wildcard services/*.c)) \
	backup.o mi_memory.o overlay.o fulldex_sas_out.o ss_wm.o fx_mtx_native.o osk_scripted.o
include $(dir $(firstword $(MAKEFILE_LIST)))../shared/app-flags.mk
