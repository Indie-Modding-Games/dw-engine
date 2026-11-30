#!/usr/bin/env bash
# Puts the engine's pieces where the launcher's Gradle project packs them into the one app of the
# phone (docs/architecture/android-launcher-bridge.md, "One app"): the game's library (dwe-game, SDL
# inside) and the team's packs, cooked into archives. The launcher's Gradle build
# (apps/launcher/src-tauri/gen/android) does the rest: the game's Java (android/src,
# android/third_party/sdl) is one of its source folders, the manifest declares the game's Activity,
# and the debug key signs the APK. Nothing staged is versioned (gen/android/app/.gitignore).
#
#   scripts/stage_android_game.sh [build-dir]
#
# Needs the NDK for llvm-strip (DWE_ANDROID_NDK or ANDROID_NDK_HOME, else the newest of the SDK) and
# a dwx of this commit that runs on this machine (DWE_DWX: the phone's own dwx is an Android
# program), which cooks the team's packs. The APK holds nothing read from a disc.
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
build="${1:-$root/build/android-arm64-release}"
main="$root/apps/launcher/src-tauri/gen/android/app/src/main"

# shellcheck disable=SC2012 # folder names of the SDK: plain version numbers
newest() { ls -1 "$1" | sort -V | tail -n1; }
sdk="${ANDROID_HOME:-${ANDROID_SDK_ROOT:-${LOCALAPPDATA:+$(
  cygpath -u "$LOCALAPPDATA" 2>/dev/null
)/Android/Sdk}}}"
ndk="${DWE_ANDROID_NDK:-${ANDROID_NDK_HOME:-$sdk/ndk/$(newest "$sdk/ndk")}}"
if command -v cygpath >/dev/null 2>&1; then ndk="$(cygpath -u "$ndk")"; fi
# shellcheck disable=SC2012 # the NDK's llvm-strip: plain names, a glob for the host
strip="$(ls "$ndk"/toolchains/llvm/prebuilt/*/bin/llvm-strip* | head -n1)"

lib="$build/apps/game/libdwe-game.so"
[[ -f "$lib" ]] || {
  echo "$lib is missing: build the android-arm64-release preset first" >&2
  exit 1
}
dwx="${DWE_DWX:-}"
[[ -x "$dwx" ]] || {
  echo "DWE_DWX must name a dwx that runs on this machine" \
    "(build the dwx_cli target of a host preset)" >&2
  exit 1
}

echo "== library"
mkdir -p "$main/jniLibs/arm64-v8a"
"$strip" --strip-unneeded -o "$main/jniLibs/arm64-v8a/libdwe-game.so" "$lib"
echo "libdwe-game.so $(du -h "$main/jniLibs/arm64-v8a/libdwe-game.so" | cut -f1)"

echo "== team packs"
packs="$main/assets/packs"
rm -rf "$packs"
mkdir -p "$packs"
for pack in "$root"/content/packs/*/; do
  [[ -f "$pack/pack.yaml" ]] && cp -r "${pack%/}" "$packs/"
done
"$root/scripts/package/cook_team_packs.sh" "$packs" "$dwx"
# shellcheck disable=SC2012 # the folder names of the packs: plain names
echo "packs: $(ls "$packs" | tr '\n' ' ')"
