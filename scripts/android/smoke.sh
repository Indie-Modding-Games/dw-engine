#!/usr/bin/env bash
# Starts the launcher APK on a running emulator (docs/architecture/android.md): installs it, opens
# the launcher, taps the disc button to open Android's file picker and keeps a screenshot of each,
# the app's log and the launcher's own log. Fails when the app is not running after the start.
# Used by .github/workflows/android.yml.
#
# Usage: scripts/android/smoke.sh <folder with the APK> <screens folder>
set -uo pipefail
apk_dir="${1:?usage: smoke.sh <apk folder> <screens folder>}"
out="${2:?usage: smoke.sh <apk folder> <screens folder>}"
package=org.indiemoddinggames.dwe
mkdir -p "$out"
abi="$(adb shell getprop ro.product.cpu.abi | tr -d '\r')"
apks="$(find "$apk_dir" -name '*.apk')"
apk="$(grep -m1 -F "$abi" <<<"$apks" || grep -m1 universal <<<"$apks" || head -1 <<<"$apks")"
echo "emulator $abi, installing $apk"
adb install -r "$apk" || exit 1
adb logcat -c

shot() {
  adb exec-out screencap -p >"$out/$1.png"
  adb shell uiautomator dump /sdcard/ui.xml >/dev/null 2>&1
  adb pull /sdcard/ui.xml "$out/$1.xml" >/dev/null 2>&1
}

# The centre of the first node whose text or description matches, from a uiautomator dump.
centre() {
  python3 - "$1" "$2" <<'PY'
import re, sys
xml = open(sys.argv[1], encoding="utf-8").read()
for node in re.findall(r"<node [^>]*>", xml):
    label = " ".join(re.findall(r'(?:text|content-desc)="([^"]*)"', node))
    if re.search(sys.argv[2], label, re.I):
        box = re.search(r'bounds="\[(\d+),(\d+)\]\[(\d+),(\d+)\]"', node)
        x1, y1, x2, y2 = map(int, box.groups())
        print((x1 + x2) // 2, (y1 + y2) // 2)
        break
PY
}

adb shell am start -W -n "$package/.MainActivity"
sleep 30
shot launcher
point="$(centre "$out/launcher.xml" 'pick your disc|^Install$')"
if [[ -n "$point" ]]; then
  # shellcheck disable=SC2086
  adb shell input tap $point
  sleep 8
  shot picker
  adb shell input keyevent KEYCODE_BACK
  sleep 3
else
  echo "no disc button in the dump"
fi
shot after
adb logcat -d >"$out/logcat.txt"
adb shell run-as "$package" sh -c 'cat files/dwe/logs/*.log' >"$out/logs.txt" 2>&1 || true
base="$(adb shell pm path "$package" | cut -d: -f2 | tr -d '\r')"
adb shell ls -laR "${base%/*}/lib" >>"$out/logs.txt" 2>&1 || true
grep -E "FATAL|AndroidRuntime|RustStdoutStderr|$package|dwe" "$out/logcat.txt" | tail -60
adb shell pidof "$package" >/dev/null || {
  echo "the launcher is not running"
  exit 1
}
