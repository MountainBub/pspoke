# Recheck each invocation, preserving the timestamp on identical command lines.
# Snapshot FLAGS on the stamp target so parallel prerequisites cannot inherit
# target-specific options such as g3_handler.o's extra -O3.
.PHONY: FORCE_BUILD_FLAGS
FORCE_BUILD_FLAGS:

$(FLAG_FILES): FORCE_BUILD_FLAGS
	@printf '%s\n' '$(subst ','"'"',$(FLAGS))' > $@.tmp && \
	if cmp -s $@.tmp $@; then rm -f $@.tmp; else mv -f $@.tmp $@; fi

EXTRA_CLEAN += $(FLAG_FILES)
