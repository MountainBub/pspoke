# Include after setting INCDIR and per-port RENDER_DEFINES.
# OPT_TEX requires the VRAM generation service and write hooks.
CFLAGS = -O2 -G0 -DSDL_MAIN_HANDLED -DSDK_PORT -DSDK_X86 -DSDK_TS -DSDK_4M -DSDK_FINALROM -DNNS_FINALROM -DMELONDS_PSP -DPSP_NATIVE_RGBA_OUTPUT=1 -ffunction-sections -fdata-sections -fno-strict-aliasing $(addprefix -I,$(INCDIR))
OPT_REL ?= -DOPT_PRESCAN -DOPT_FASTDECODE -DOPT_MATH_CLIP -DOPT_MATH_BOX -DOPT_MATH_SCALE -DOPT_MATH_SCALE_NOP -DOPT_MATH_MUL43 -DOPT_MATH_LAZYFIN -DOPT_GE_ASYNC
# Keep frame diagnostics independent of the per-command timer probes.
DEV ?= 0
G3_HWPROF ?= 1
ifeq ($(DEV),1)
OPT_REL += -DPSP_NATIVE_DEV
ifeq ($(G3_HWPROF),1)
OPT_REL += -DPSP_NATIVE_G3_HWPROF
endif
endif
OPT_TEX ?= -DOPT_TEX_DIRTY
CXXFLAGS = $(RENDER_DEFINES) $(CFLAGS) -std=gnu++17 -fno-exceptions -fno-rtti $(OPT_REL) $(OPT_TEX) $(RENDER_EXTRA)
CXX = psp-g++
AR = psp-ar

# The two ports compile local .cpp files. SoulSilver's wrappers include
# shared sources, which the compiler also records in each dependency file.
.DEFAULT_GOAL := all
.PHONY: all clean check-renderer
RENDER_OBJECTS := render-gu2d.o g3_backend.o frontend.o g3_handler.o
VERIFY_OBJECTS := $(RENDER_OBJECTS:.o=.verify.o)
ENGINE_OBJECTS := native_gpu.o GPU2D_Soft.o
VERIFY_FLAGS := -DPSPOKE_FULLDEX -DPSP_NATIVE_DECODE_ORACLE -DPSP_NATIVE_LIST_CACHE_VERIFY -DOPT_TEX_VERIFY
RENDER_DEPS := $(RENDER_OBJECTS:.o=.d) $(VERIFY_OBJECTS:.o=.d)

FLAG_FILES := .renderer-flags .verify-flags
.renderer-flags: private FLAGS := $(CXX) $(CXXFLAGS)
.verify-flags: private FLAGS := $(CXX) $(CXXFLAGS) $(VERIFY_FLAGS)
include $(SHARED)/../shared/build-flags.mk

all: libnative-render-gu2d.a

check-renderer:
	$(CXX) $(CXXFLAGS) $(VERIFY_FLAGS) -Werror=pointer-arith -Werror=format -fsyntax-only $(RENDER_OBJECTS:.o=.cpp)

# Keep comparison objects separate even if a replay is interrupted.
g3_handler.o g3_handler.verify.o: CXXFLAGS += -O3
$(RENDER_OBJECTS): %.o: %.cpp $(SHARED)/renderer.mk Makefile .renderer-flags
	$(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@
$(VERIFY_OBJECTS): %.verify.o: %.cpp $(SHARED)/renderer.mk Makefile .verify-flags
	$(CXX) $(CXXFLAGS) $(VERIFY_FLAGS) -MMD -MP -c $< -o $@

libnative-render-gu2d.a: $(RENDER_OBJECTS) $(ENGINE_OBJECTS)
	$(AR) rcs $@ $^
libverify-render.a: $(VERIFY_OBJECTS) $(ENGINE_OBJECTS)
	$(AR) rcs $@ $^

clean:
	rm -f $(VERIFY_OBJECTS) $(RENDER_OBJECTS) $(RENDER_DEPS) libverify-render.a libnative-render-gu2d.a $(RENDER_CLEAN) $(FLAG_FILES)
-include $(RENDER_DEPS)
