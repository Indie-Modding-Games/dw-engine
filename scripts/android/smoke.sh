#!/usr/bin/env bash
# Starts the launcher APK on a running emulator (docs/architecture/android.md): installs it, opens
# the launcher, taps Install to open Android's file picker and keeps a screenshot of each, the
# app's log and the launcher's own log. Every step has its own time limit, so a stuck step fails
# the job with its name instead of hanging. Used by .github/workflows/android.yml.
#
# Usage: scripts/android/smoke.sh <folder with the APK> <screens folder>
set -uo pipefail
apk_dir="${1:?usage: smoke.sh <apk folder> <screens folder>}"
out="${2:?usage: smoke.sh <apk folder> <screens folder>}"
package=org.indiemoddinggames.dwe
mkdir -p "$out"

fail() {
  echo "::error::smoke: $*"
  exit 1
}

# adb with a time limit and no stdin, so it never waits on the runner's input.
run() {
  local limit="$1"
  shift
  timeout "$limit" adb "$@" </dev/null
}

shot() {
  echo "== screenshot $1"
  run 30 exec-out screencap -p >"$out/$1.png" || fail "screencap $1"
}

# Dumps the screen's accessibility tree into $out/$1.xml.
dump() {
  run 40 shell uiautomator dump /sdcard/ui.xml >/dev/null 2>&1 || return 1
  run 20 pull /sdcard/ui.xml "$out/$1.xml" >/dev/null 2>&1
}

# The centre of the first node whose resource id, text or description matches, from a dump.
centre() {
  python3 - "$1" "$2" <<'PY'
import re, sys
xml = open(sys.argv[1], encoding="utf-8").read()
for node in re.findall(r"<node [^>]*>", xml):
    values = re.findall(r'(?:resource-id|text|content-desc)="([^"]*)"', node)
    if any(re.search(sys.argv[2], value) for value in values if value):
        box = re.search(r'bounds="\[(\d+),(\d+)\]\[(\d+),(\d+)\]"', node)
        x1, y1, x2, y2 = map(int, box.groups())
        print((x1 + x2) // 2, (y1 + y2) // 2)
        break
PY
}

top_activity() {
  run 20 shell dumpsys activity activities | grep -m1 -E 'topResumedActivity|mResumedActivity'
}

finish() {
  echo "== logs"
  run 60 logcat -d >"$out/logcat.txt" 2>&1
  run 30 shell run-as "$package" sh -c 'cat files/dwe/logs/*.log' >"$out/logs.txt" 2>&1
  local base
  base="$(run 20 shell pm path "$package" | cut -d: -f2 | tr -d '\r')"
  run 20 shell ls -laR "${base%/*}/lib" >>"$out/logs.txt" 2>&1
  grep -E "FATAL|AndroidRuntime: |RustStdoutStderr" "$out/logcat.txt" | tail -40
}
trap finish EXIT

echo "== install"
abi="$(run 20 shell getprop ro.product.cpu.abi | tr -d '\r')"
apks="$(find "$apk_dir" -name '*.apk')"
apk="$(grep -m1 -F "$abi" <<<"$apks" || grep -m1 universal <<<"$apks" || head -1 <<<"$apks")"
echo "emulator $abi, installing $apk"
run 180 install -r "$apk" || fail "install $apk"
run 20 logcat -c

echo "== start"
run 60 shell am start -W -n "$package/.MainActivity" || fail "am start"

# The page fills the WebView's accessibility tree once it is drawn.
echo "== wait for the launcher's page"
point=""
for _ in $(seq 1 12); do
  sleep 5
  dump launcher && point="$(centre "$out/launcher.xml" '^mainAction$')"
  [[ -n "$point" ]] && break
done
shot launcher
[[ -n "$point" ]] || fail "the launcher's page did not show its main button within a minute"
run 20 shell pidof "$package" >/dev/null || fail "the launcher is not running"

echo "== open the file picker at $point"
# shellcheck disable=SC2086
run 20 shell input tap $point || fail "tap"
picker=""
for _ in $(seq 1 10); do
  sleep 2
  picker="$(top_activity)"
  grep -qi documentsui <<<"$picker" && break
done
echo "$picker"
sleep 3
shot picker
grep -qi documentsui <<<"$picker" || fail "Install did not open the file picker"
run 20 shell input keyevent KEYCODE_BACK
sleep 3
run 20 shell pidof "$package" >/dev/null || fail "the launcher closed after the picker"
echo "== done"
