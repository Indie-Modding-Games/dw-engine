#!/usr/bin/env bash
# Nothing read from a disc in any game package or .deb of a release folder: the packagers' own check
# (packages/tooling/package/no_disc_data.sh), again on what ships (release.yml, intel-mac.yml).
#
# Usage: packages/tooling/ci/no_disc_data_check.sh <folder>
set -euo pipefail
folder="${1:?usage: no_disc_data_check.sh <folder>}"
# shellcheck source=../package/no_disc_data.sh
source "$(dirname "${BASH_SOURCE[0]}")/../package/no_disc_data.sh"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
shopt -s nullglob
for tarball in "$folder"/dwe-game-*.tar.xz; do
  rm -rf "$work/game" && mkdir -p "$work/game"
  tar -C "$work/game" -xJf "$tarball"
  package_no_disc_data "$work/game" "$(basename "$tarball")"
done
for deb in "$folder"/*.deb; do
  if dpkg-deb -c "$deb" | awk '{ printf "%s%c", $6, 0 }' | policy_forbidden_paths_in >&2; then
    echo "$(basename "$deb") holds disc data" >&2
    exit 1
  fi
done
