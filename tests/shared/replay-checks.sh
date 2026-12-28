#!/usr/bin/env bash
set -euo pipefail
ROOT=$PWD
OUT=$1
RAN=,
source tests/replay-checks.sh
result() { verdict=$1; }
check() {
    local expected=$1 verdict="" input=$2
    shift 2
    printf '%s\n' "$input" > "$OUT/sample.log"
    judge "${scenario:-sample}" "$OUT/sample.log" "$@"
    if [[ "$verdict" != "$expected" ]]; then
        echo "Expected $expected, got $verdict for $* with $input" >&2
        exit 1
    fi
}
exit_line='stdout: [NATIVE-FRAME] clean bounded probe exit'
check PASS "$exit_line" no-quit
check FAIL "unclean bounded probe exit"
check FAIL "$exit_line" unknown-check
check FAIL "$exit_line" log:
check FAIL "[QUIT] $exit_line" no-quit
for tag in LIST TEX GEASYNC BORROW; do
    check FAIL "[$tag-VERIFY] MISMATCH
$exit_line"
    check FAIL "[$tag-VERIFY] checked=500 mismatches=12
$exit_line"
    check PASS "[$tag-VERIFY] checked=500 mismatches=0
$exit_line"
done
check PASS "[LIST-VERIFY] checked=10000
$exit_line"
# Math ratios report mismatches/checks. boxfallback counts uses only.
math='[OPT-ORACLE] frame=300 clip=0/500 scale=0/100 mul43=0/20 box=0/12 boxfallback=3 corners=0/60 lazyfin=0/42'
check PASS "$math
$exit_line"
for op in clip scale mul43 box corners lazyfin; do
    check FAIL "${math/$op=0/$op=1}
$exit_line"
done
for message in 'MISMATCH type=5' 'PURE MISMATCH size=40' 'checked=20 mismatches=1' 'mismatches=0 pure_mismatches=2'; do
    check FAIL "[DECODE-ORACLE] $message $exit_line"
done
check PASS "[DECODE-ORACLE] checked=20 mismatches=0 pure_mismatches=0 $exit_line"
for trap in '[FATAL]' 'SS-MISSING' '[SS-OVERLAY] unsupported' '[OVERLAY] unsupported' '[OPT-ORACLE] MISMATCH' GF_ASSERT SIGSEGV 'Invalid address'; do
    check FAIL "$trap $exit_line"
done
check PASS "[DIAG] warp done at map 220
[DIAG] run script 4
[OVERLAY] load id=100
$exit_line" map:220 script:4 plat-overlay:100
check FAIL "[DIAG] warp to map 220 (31,29) $exit_line" map:220
check FAIL "[DIAG] warp done at map 2200 $exit_line" map:220
check FAIL "[DIAG] run script 40 $exit_line" script:4
check FAIL "[OVERLAY] load id=1000 $exit_line" plat-overlay:100
check PASS "[SS-OVERLAY] native load id=12 $exit_line" overlay:12
check FAIL "[SS-OVERLAY] native load id=120 $exit_line" overlay:12
check FAIL "$exit_line" 'log:[FF] fast-forward on (2x)'
check FAIL "[OVERLAY] load id=100 $exit_line" 'plat-overlay:.*'
# 363 teal pixels in the main panel, one more just outside it.
python3 - "$OUT/sample.png" <<'PY'
from pathlib import Path
import struct, sys, zlib
def chunk(tag, data):
    return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data))
header = struct.pack(">IIBBBBB", 364, 1, 8, 2, 0, 0, 0)
row = bytes([0]) + bytes([0, 150, 200]) * 364
Path(sys.argv[1]).write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) +
                              chunk(b"IDAT", zlib.compress(row)) + chunk(b"IEND", b""))
PY
check PASS "$exit_line" belts:363
check FAIL "$exit_line" belts:364

coverage='[DECODE-ORACLE] checked=20 mismatches=0
[LIST-VERIFY] checked=10
[TEX-VERIFY] checked=30 mismatches=0'
for scenario in spear-pillar geonet; do
    VERIFY=0 check PASS "$exit_line"
    VERIFY=1 check FAIL "$exit_line"
    VERIFY=1 check PASS "$coverage
$exit_line"
    for tag in DECODE-ORACLE LIST-VERIFY TEX-VERIFY; do
        VERIFY=1 check FAIL "$(printf '%s\n' "$coverage" | grep -vF "[$tag]")
$exit_line"
    done
    VERIFY=1 check FAIL "${coverage/checked=30/checked=0}
$exit_line"
    VERIFY=1 check FAIL "${coverage/mismatches=0/mismatches=1}
$exit_line"
done
scenario=boot VERIFY=1 check PASS "$exit_line"
