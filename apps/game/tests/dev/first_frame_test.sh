#!/usr/bin/env bash
# Starts a development view of the built game on the software Vulkan driver, without a display, and
# waits for its first frame: the game has to draw it, and to end well when it is asked to quit.
#
# Usage: first_frame_test.sh <dwe-game> <exit code of a skipped test> <the view's arguments...>
set -euo pipefail
game="${1:?the game}"
skipped="${2:?exit code of a skipped test}"
shift 2
readonly FRAME_SECONDS=90 QUIT_SECONDS=20
readonly DRIVER=/usr/share/vulkan/icd.d/lvp_icd.json

if [[ ! -x "$game" ]]; then
  echo "skipped: a change only to tests builds no game ($game)"
  exit "$skipped"
fi
if [[ ! -f "$DRIVER" ]]; then
  echo "skipped: no software Vulkan driver here ($DRIVER)"
  exit "$skipped"
fi

home="$(mktemp -d)"
pid=
trap '[[ -z "$pid" ]] || kill -KILL "$pid" 2>/dev/null || true; rm -rf "$home"' EXIT
export HOME="$home" XDG_CONFIG_HOME="$home/config" XDG_DATA_HOME="$home/data"
export XDG_CACHE_HOME="$home/cache" VK_DRIVER_FILES="$DRIVER"
export SDL_VIDEO_DRIVER=offscreen SDL_AUDIO_DRIVER=dummy
log="$home/game.log"

fail() {
  cat "$log"
  echo "FAILED: $1"
  exit 1
}

# wait_until <seconds> <command...>: false when the time is over.
wait_until() {
  local deadline=$((SECONDS + $1))
  shift
  until "$@"; do
    ((SECONDS < deadline)) || return 1
    sleep 0.1
  done
}
ended() { ! kill -0 "$pid" 2>/dev/null; }
drawn() { grep -q "the first frame is drawn" "$log"; }
drawn_or_ended() { drawn || ended; }

"$game" "$@" >"$log" 2>&1 &
pid=$!
wait_until "$FRAME_SECONDS" drawn_or_ended || fail "no frame in $FRAME_SECONDS s"
drawn || fail "the game ended before its first frame"

kill -TERM "$pid"
wait_until "$QUIT_SECONDS" ended || fail "still running $QUIT_SECONDS s after it was asked to quit"
status=0
wait "$pid" || status=$?
pid=
((status == 0)) || fail "the game ended with $status"
echo "ok: $* drew its first frame and quit"
