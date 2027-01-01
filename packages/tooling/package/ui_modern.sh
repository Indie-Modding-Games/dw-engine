#!/usr/bin/env bash
# Puts the second interface (the dw-ui-modern repository) in build/ui_modern/<system>, ready to link
# into the game, and prints that folder: DWE_UI_BACKEND_DIRS="orion=<folder>". That repository's
# releases hold an archive per system with its sources, its screens and its runtime already built,
# so the game's build needs no Rust and no Node.
#
# ui_modern.sha256 pins the release: it is the SHA256SUMS file of that release, as it is.
#
# Usage: packages/tooling/package/ui_modern.sh <system>, one of the archives in ui_modern.sha256:
#   x86_64-unknown-linux-gnu, x86_64-pc-windows-msvc, aarch64-linux-android, x86_64-linux-android
#
# DWE_UI_MODERN_URL takes the archives from elsewhere, such as file:///folder.
set -euo pipefail

system="${1:?usage: ui_modern.sh <system>}"
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
target="$(cd "$here/../../.." && pwd)/build/ui_modern/$system"
url="${DWE_UI_MODERN_URL:-https://github.com/Indie-Modding-Games/dw-ui-modern/releases/download}"

read -r sha256 archive < <(grep -- "/dw-ui-modern-$system\.tar\.xz$" "$here/ui_modern.sha256") || {
  echo "ui_modern: ui_modern.sha256 has no archive for $system" >&2
  exit 1
}
if [[ "$(cat "$target/.sha256" 2>/dev/null)" != "$sha256" ]]; then
  rm -rf "$target"
  mkdir -p "$target"
  curl -fsSL --retry 3 --retry-all-errors "$url/$archive" -o "$target.tar.xz"
  echo "$sha256  $target.tar.xz" | sha256sum -c - >/dev/null || {
    echo "ui_modern: wrong checksum for $archive" >&2
    exit 1
  }
  tar -xJf "$target.tar.xz" -C "$target" --strip-components=1
  rm "$target.tar.xz"
  echo "$sha256" >"$target/.sha256"
fi
echo "$target"
