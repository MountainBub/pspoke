# Only local compilations use this application's flags. Imported objects keep
# their original producer's dependencies.
FLAG_FILES := .compile-flags .link-flags
.compile-flags: private FLAGS := $(CC) $(CPPFLAGS) $(CFLAGS)
.link-flags: private FLAGS := $(LINK.c) $(OBJS) $(LIBS)
$(filter-out $(APP_INDEPENDENT_OBJECTS),$(patsubst %.c,%.o,$(wildcard *.c))) $(APP_EXTRA_OBJECTS): .compile-flags

# The SDK passes every ELF prerequisite ($^) to the linker. Invalidate one
# linked object on a renderer or wrap change to keep the stamp out of $^.
frame.o: .link-flags
include $(dir $(lastword $(MAKEFILE_LIST)))build-flags.mk
