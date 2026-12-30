#!/usr/bin/env bash
# Usage: packages/tooling/package/android_packs.sh <desktop dwe-beta-*.tar.xz> <output .tar.xz>
set -euo pipefail

[[ $# -eq 2 ]] || {
  echo "usage: $0 <desktop package .tar.xz> <output .tar.xz>" >&2
  exit 2
}
source_tarball="$1"
output="$2"
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
work="$(mktemp -d "${TMPDIR:-/tmp}/dwe-android-packs.XXXXXX")"
trap 'rm -rf "$work"' EXIT

# shellcheck source=packages/tooling/package/tarball.sh
source "$here/tarball.sh"
top="$(tarball_top "$source_tarball")"
mkdir -p "$work/in" "$work/dwe-android-packs"
# The phone's game links only the classic interface and could not open another one.
tar -C "$work/in" -xJf "$source_tarball" --exclude="$top/packs/ui_modern.pak" \
  --wildcards "$top/packs/*.pak"
shopt -s nullglob
paks=("$work/in/$top"/packs/*.pak)
[[ -f "$work/in/$top/packs/game.pak" ]] || {
  echo "android_packs: $source_tarball has no packs/game.pak" >&2
  exit 1
}
cp "${paks[@]}" "$work/dwe-android-packs/"

# Nothing read from a disc: the same check every package passes.
# shellcheck source=packages/tooling/package/no_disc_data.sh
source "$here/no_disc_data.sh"
package_no_disc_data "$work/dwe-android-packs" android_packs || exit 1

mkdir -p "$(dirname "$output")"
output="$(cd "$(dirname "$output")" && pwd)/$(basename "$output")"
tar -C "$work" --sort=name --owner=0 --group=0 --numeric-owner -cJf "$output" dwe-android-packs
echo "android_packs: $output ($(printf '%s ' "${paks[@]##*/}"))"
