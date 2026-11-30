# shellcheck shell=bash

tarball_top() { tar -tJf "$1" | sed -n '1s|/.*||p'; }

tarball_member() {
  local tarball="$1" top="$2" member="$3"
  tar -xJOf "$tarball" "$top/$member" 2>/dev/null | tr -d '[:space:]' || true
}
