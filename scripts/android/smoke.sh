#!/usr/bin/env bash
# Starts the APK on a running emulator (docs/architecture/android.md): installs it, opens the
# launcher, then the game through the launcher's debug start, and keeps a screenshot of each and the
# app's log. Used by .github/workflows/android.yml.
#
# Usage: scripts/android/smoke.sh <folder with the APK> <screens folder>
set -uo pipefail
apk_dir="${1:?usage: smoke.sh <apk folder> <screens folder>}"
out="${2:?usage: smoke.sh <apk folder> <screens folder>}"
package=org.indiemoddinggames.dwe
mkdir -p "$out"
apk="$(find "$apk_dir" -name '*.apk' | head -1)"
adb install -r "$apk" || exit 1
adb shell getprop ro.product.cpu.abi
adb logcat -c

shot() {
  adb exec-out screencap -p >"$out/$1.png"
  adb shell dumpsys activity activities | grep -E 'topResumedActivity|mResumedActivity' | head -2
}

adb shell am start -W -n "$package/.MainActivity"
sleep 25
shot launcher
adb shell am start -W -n "$package/.MainActivity" --ez dwe_start_game true
sleep 30
shot game
adb logcat -d >"$out/logcat.txt"
adb shell run-as "$package" sh -c 'cat files/dwe/logs/*.log' >"$out/logs.txt" 2>&1 || true
grep -E "FATAL|AndroidRuntime|$package|SDL|dwe" "$out/logcat.txt" | tail -80
adb shell pidof "$package" >/dev/null
