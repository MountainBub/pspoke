# Lines that mean the game trapped, asserted or lost an overlay. PPSSPP mirrors the game's stdout into run.log.
TRAPS='FATAL\]|SS-MISSING|OVERLAY\] unsupported|GF_ASSERT|SIGSEGV|invalid input range|[Ii]nvalid address|Jumped to invalid'
TRAPS+='|OPT-ORACLE\] (MISMATCH|.* (clip|scale|mul43|box|corners|lazyfin)=[1-9][0-9]*/)'
TRAPS+='|DECODE-ORACLE\] (PURE MISMATCH|MISMATCH|.*mismatches=[1-9])|[-A-Z0-9]+-VERIFY\] (MISMATCH|.*mismatches=[1-9])'

# judge NAME LOG CHECK... : traps=0 and a clean bounded exit, plus optional overlay:<id> / log:<text> checks.
judge(){ local name=$1 log=$2; shift 2; local why="" n c
  n=$(grep -a -c -E "$TRAPS" "$log" || true); [ "$n" = 0 ] || why="$why traps=$n"
  RAN="$RAN$name,"
  grep -a -qF '[NATIVE-FRAME] clean bounded probe exit' "$log" || why="$why no-clean-exit"
  # These replays are long enough to exercise all three periodic counters.
  if [[ ${VERIFY:-0} = 1 && ( "$name" = spear-pillar || "$name" = geonet ) ]]; then
    for c in DECODE-ORACLE LIST-VERIFY TEX-VERIFY; do
      grep -a -qE "\\[$c\\] checked=[1-9][0-9]*([[:space:]]|$)" "$log" || why="$why no-coverage:$c"
    done
  fi
  for c in "$@"; do
    case "$c" in
      overlay:*|plat-overlay:*|map:*|script:*|belts:*)
        if [[ ! ${c#*:} =~ ^[0-9]+$ ]]; then
          why="$why invalid-check:$c"
          continue
        fi ;;
    esac
    case "$c" in
    overlay:*) grep -a -q -E "SS-OVERLAY\] native load id=${c#overlay:}([^0-9]|$)" "$log" || why="$why missing-overlay-${c#overlay:}";;
    plat-overlay:*) grep -a -qE "\[OVERLAY\] load id=${c#plat-overlay:}([^0-9]|$)" "$log" || why="$why missing-$c";;
    map:*) grep -a -qE "\[DIAG\] warp done at map ${c#map:}([^0-9]|$)" "$log" || why="$why missing-$c";;
    script:*) grep -a -qE "\[DIAG\] run script ${c#script:}([^0-9]|$)" "$log" || why="$why missing-$c";;
    log:) why="$why empty-log-check";;
    log:*) grep -a -q -F -- "${c#log:}" "$log" || why="$why missing-log:'${c#log:}'";;
    no-quit) if grep -a -qF "[QUIT]" "$log"; then why="$why premature-quit"; fi ;;
    belts:*) python3 "$ROOT/tests/platinum/count_belt_pixels.py" "$OUT/$name.png" "${c#belts:}" >/dev/null || why="$why belts-not-drawn";;
    *) why="$why unknown-check:$c";;
  esac; done
  local fps; fps=$(grep -a -o 'average_fps=[0-9.]*' "$log" | tail -1 | cut -d= -f2 || true); [ -z "$fps" ] || fps="emulator fps $fps"
  if [ -z "$why" ]; then result PASS "$name" "$fps"; else result FAIL "$name" "${why# } (see .work/tests/$name.log and .png)"; fi; }
