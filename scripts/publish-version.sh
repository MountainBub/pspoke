#!/usr/bin/env bash
# Publish an already built game folder under the version in VERSION.
set -euo pipefail
cd "$(dirname "$0")/.."
version=$(cat VERSION)
[[ "$version" =~ ^[0-9]+\.[0-9]+\.[0-9]+(-beta)?$ ]] || { echo "Invalid VERSION" >&2; exit 1; }
source_dir=${1:?Pass the built game directory}
[[ -f "$source_dir/EBOOT.PBP" ]] || { echo "Missing EBOOT.PBP" >&2; exit 1; }
[[ -f "$source_dir/pspoke.cfg" ]] || { echo "Missing pspoke.cfg" >&2; exit 1; }
case "${2:-platinum}" in
  platinum|fulldex) folder=NativePlatinum ;;
  soulsilver) folder=NativeSoulSilver ;;
  *) echo "Unknown release target" >&2; exit 1 ;;
esac
release="dist/releases/${folder}-v$version"
[[ ! -e "$release" ]] || { echo "Version already published: $release" >&2; exit 1; }
mkdir -p "$release/${folder}"
cp "$source_dir/EBOOT.PBP" "$release/${folder}/"
cp "$source_dir/pspoke.cfg" "$release/${folder}/"
printf '%s\n' "$version" > "$release/VERSION"
(cd "$release" && sha256sum "$folder"/* > SHA256SUMS)
(cd dist/releases && python3 -m zipfile -c "${folder}-v$version.zip" "${folder}-v$version")
printf '%s\n' "$version" > dist/releases/LATEST
printf 'Published %s\n' "$release"
