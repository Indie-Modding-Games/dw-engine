#!/usr/bin/env bash
# Starts the launcher APK on a running emulator (docs/architecture/android.md): installs it, opens
# the launcher and keeps a screenshot, the app's log and the launcher's own log. Fails when the app
# is not running after the start. Used by .github/workflows/android.yml.
#
# Usage: scripts/android/smoke.sh <folder with the APK> <screens folder>
set -uo pipefail
apk_dir="${1:?usage: smoke.sh <apk folder> <screens folder>}"
out="${2:?usage: smoke.sh <apk folder> <screens folder>}"
package=org.indiemoddinggames.dwe
mkdir -p "$out"
abi="$(adb shell getprop ro.product.cpu.abi | tr -d '\r')"
apks="$(find "$apk_dir" -name '*.apk')"
apk="$(grep -i -m1 -E "universal|${abi//_/.}" <<<"$apks" || head -1 <<<"$apks")"
echo "emulator $abi, installing $apk"
adb install -r "$apk" || exit 1
adb logcat -c
adb shell am start -W -n "$package/.MainActivity"
sleep 30
adb exec-out screencap -p >"$out/launcher.png"
adb shell uiautomator dump /sdcard/ui.xml >/dev/null 2>&1
adb pull /sdcard/ui.xml "$out/ui.xml" >/dev/null 2>&1
adb logcat -d >"$out/logcat.txt"
adb shell run-as "$package" sh -c 'cat files/dwe/logs/*.log' >"$out/logs.txt" 2>&1 || true
base="$(adb shell pm path "$package" | cut -d: -f2 | tr -d '\r')"
adb shell ls -laR "${base%/*}/lib" >>"$out/logs.txt" 2>&1 || true
grep -E "FATAL|AndroidRuntime|RustStdoutStderr|$package|dwe" "$out/logcat.txt" | tail -60
adb shell pidof "$package" >/dev/null || {
  echo "the launcher is not running"
  exit 1
}
