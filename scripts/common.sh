# Shared helpers for pspoke build scripts (sourced, not run).
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
CACHE="${PSPPOKE_CACHE:-$ROOT/.cache}"
# PSP toolchain: your own install if PSPDEV is set, otherwise the pinned copy scripts/toolchain.sh downloads.
if [ -n "${PSPDEV:-}" ]; then PSPPOKE_OWN_TOOLCHAIN=1; else PSPPOKE_OWN_TOOLCHAIN=0; PSPDEV="$CACHE/pspdev"; fi
export PSPDEV PSPPOKE_OWN_TOOLCHAIN
export PATH="$PSPDEV/bin:$PATH"
log(){ printf '\033[1m==> %s\033[0m\n' "$*"; }
die(){ printf 'error: %s\n' "$*" >&2; exit 1; }
# step NAME CMD... : run CMD in a subshell, keep its output in $LOGS/NAME.log, stop on failure.
step(){ local n=$1; shift; printf '    %-22s' "$n"; if ( "$@" ) > "$LOGS/$n.log" 2>&1; then echo ok; else echo "FAILED (see $LOGS/$n.log)"; tail -15 "$LOGS/$n.log" >&2; exit 1; fi; }
need(){ command -v "$1" >/dev/null 2>&1 || die "$1 not found. $2"; }
sha1(){ if command -v sha1sum >/dev/null; then sha1sum "$1" | cut -d' ' -f1; else shasum -a 1 "$1" | cut -d' ' -f1; fi; }

# One entry per supported cartridge. The filename also determines its PSP folder.
game_info(){
  case "$1" in
    platinum|fulldex|platinum-wide)
      GAME=platinum
      FILE=Platinum
      NAME="Pokémon Platinum (US, Rev 1)"
      EXPECT=0862ec35b24de5c7e2dcb88c9eea0873110d755c ;;
    soulsilver)
      GAME=soulsilver
      FILE=SoulSilver
      NAME="Pokémon SoulSilver (US)"
      EXPECT=f8dc38ea20c17541a43b58c5e6d18c1732c7e582 ;;
    *) return 1 ;;
  esac
  DIR="Native$FILE"
}
