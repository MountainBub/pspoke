#!/usr/bin/env bash
# Check the linked OSK implementation, even when a stale object survives a relink.
set -euo pipefail
elf=$1
normal='[OSK] requested limit='
scripted='[OSK] scripted input: skipped'
case "$2" in
  release) expected=$normal; forbidden=$scripted ;;
  scripted) expected=$scripted; forbidden=$normal ;;
  *) exit 2 ;;
esac
if ! LC_ALL=C grep -aFq "$expected" "$elf" || LC_ALL=C grep -aFq "$forbidden" "$elf"; then
  echo "Wrong keyboard implementation in $elf (expected $2)" >&2
  exit 1
fi
