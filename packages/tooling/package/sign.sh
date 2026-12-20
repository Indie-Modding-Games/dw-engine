#!/usr/bin/env bash
# Signs release files with tauri's signer (the key the launcher's updater checks), writing
# <file>.sig next to each.
#
# Usage: packages/tooling/package/sign.sh <file>...
# Environment:
#   TAURI_SIGNING_PRIVATE_KEY           the key itself or its path
#   TAURI_SIGNING_PRIVATE_KEY_PASSWORD  its password
#   DWE_TAURI_CLI                       the tauri program (default: tauri on PATH, CI's
#                                       release-signer action installs it); npm install -g
#                                       @tauri-apps/cli@2.12.4 gives one
set -euo pipefail

(($#)) || {
  echo "sign.sh: needs a file" >&2
  exit 2
}
tauri="${DWE_TAURI_CLI:-tauri}"
command -v "$tauri" >/dev/null || {
  echo "sign.sh: no tauri program ($tauri); set DWE_TAURI_CLI or" \
    "npm install -g @tauri-apps/cli@2.12.4" >&2
  exit 1
}
[[ -v TAURI_SIGNING_PRIVATE_KEY_PASSWORD ]] || export TAURI_SIGNING_PRIVATE_KEY_PASSWORD=""
for file in "$@"; do
  "$tauri" signer sign "$file" >/dev/null
done
