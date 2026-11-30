#!/usr/bin/env bash
# Builds the Android package of a release: the team's packs (the game pack and the translations,
# already cooked into .pak archives) in the layout the launcher on the phone sends to the game
# (android_content::send_packs: every top-level entry of the unpacked archive goes into the game's
# files/packs). It holds nothing else: the engine ships inside the APK, and the packs are the same
# bytes on every system (scripts/package/cook_team_packs.sh), so they are taken from a desktop
# package of the same build instead of being cooked again.
#
# Usage: scripts/package/android_packs.sh <desktop dwe-beta-*.tar.xz> <output .tar.xz>
# The output holds one top folder (dwe-android-packs/, the launcher skips it when it unpacks) and
# the *.pak files in it.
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

top="$(tar -tJf "$source_tarball" | sed -n '1s|/.*||p')"
mkdir -p "$work/in" "$work/dwe-android-packs"
tar -C "$work/in" -xJf "$source_tarball" --wildcards "$top/packs/*.pak"
shopt -s nullglob
paks=("$work/in/$top"/packs/*.pak)
[[ -f "$work/in/$top/packs/game.pak" ]] || {
  echo "android_packs: $source_tarball has no packs/game.pak" >&2
  exit 1
}
cp "${paks[@]}" "$work/dwe-android-packs/"

# Nothing read from a disc: the same check every package passes.
# shellcheck source=scripts/package/no_disc_data.sh
source "$here/no_disc_data.sh"
package_no_disc_data "$work/dwe-android-packs" android_packs || exit 1

mkdir -p "$(dirname "$output")"
output="$(cd "$(dirname "$output")" && pwd)/$(basename "$output")"
tar -C "$work" --sort=name --owner=0 --group=0 --numeric-owner -cJf "$output" dwe-android-packs
echo "android_packs: $output ($(printf '%s ' "${paks[@]##*/}"))"
