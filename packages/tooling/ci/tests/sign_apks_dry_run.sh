#!/usr/bin/env bash
# release.yml's APK signing (packages/tooling/ci/sign_apks.sh) on throwaway APKs with throwaway
# keys, as ci.yml's release-dry-run job runs it: debug-signed APKs come out signed with the release
# key alone, and an APK without the game or a reused APK not signed with the release key is refused.
# Needs ANDROID_HOME (aapt2, apksigner, a platform's android.jar) and keytool.
set -euo pipefail
ci="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
android_home="${ANDROID_HOME:?set ANDROID_HOME to the Android SDK}"
tools="$(find "$android_home/build-tools" -mindepth 1 -maxdepth 1 -type d | sort -V | tail -1)"
platform="$(find "$android_home/platforms" -mindepth 1 -maxdepth 1 -type d -name 'android-*' \
  | sort -V | tail -1)"
export DWE_ANDROID_KEYSTORE_PASSWORD="dry-run-$RANDOM$RANDOM"

key() {
  keytool -genkeypair -keystore "$work/$1.jks" -storepass:env DWE_ANDROID_KEYSTORE_PASSWORD \
    -keypass:env DWE_ANDROID_KEYSTORE_PASSWORD -alias dwe -keyalg RSA -keysize 2048 -validity 2 \
    -dname "CN=dwe $1 dry run" >/dev/null 2>&1
}
key debug
key release
DWE_ANDROID_KEYSTORE="$(base64 -w0 "$work/release.jks")"
export DWE_ANDROID_KEYSTORE

cat >"$work/AndroidManifest.xml" <<'EOF'
<manifest xmlns:android="http://schemas.android.com/apk/res/android" package="org.dwe.dryrun"
  android:versionCode="1" android:versionName="1">
  <uses-sdk android:minSdkVersion="24" android:targetSdkVersion="34"/>
  <application/>
</manifest>
EOF
"$tools/aapt2" link -o "$work/base.apk" -I "$platform/android.jar" \
  --manifest "$work/AndroidManifest.xml"

# <folder> <abi name in the file> <abi folder> [file to leave out]
apk() {
  local out="$1/dwe-launcher_0.0.0_android-$2.apk"
  mkdir -p "$1"
  cp "$work/base.apk" "$out"
  python3 - "$out" "$3" "${4:-}" <<'EOF'
import sys, zipfile
apk, abi, skip = sys.argv[1:]
with zipfile.ZipFile(apk, "a") as out:
    for name in (f"lib/{abi}/libdwe-game.so", f"lib/{abi}/libdwx.so", "assets/packs/game.pak",
                 "assets/EXTRACTOR_VERSION"):
        if name != skip:
            out.writestr(name, b"dry run")
EOF
  "$tools/apksigner" sign --ks "$work/debug.jks" --ks-key-alias dwe \
    --ks-pass env:DWE_ANDROID_KEYSTORE_PASSWORD --key-pass env:DWE_ANDROID_KEYSTORE_PASSWORD \
    --v4-signing-enabled false "$out"
}

refused() {
  local what="$1" folder="$2"
  if "$ci/sign_apks.sh" "$folder" >"$work/out.txt" 2>&1; then
    cat "$work/out.txt" >&2
    echo "dry run: $what was not refused" >&2
    exit 1
  fi
  echo "dry run: $what is refused: $(grep -v '^Signer\|^V[0-9]' "$work/out.txt" | tail -1)"
}

apk "$work/good" arm64 arm64-v8a
apk "$work/good" x86_64 x86_64
"$ci/sign_apks.sh" "$work/good"
"$ci/sign_apks.sh" "$work/good"
for file in "$work"/good/*.apk; do touch "$file.sig"; done
"$ci/sign_apks.sh" "$work/good"

apk "$work/no-game" arm64 arm64-v8a lib/arm64-v8a/libdwx.so
apk "$work/no-game" x86_64 x86_64
refused "an APK without dwx" "$work/no-game"

apk "$work/reused" arm64 arm64-v8a
apk "$work/reused" x86_64 x86_64
for file in "$work"/reused/*.apk; do touch "$file.sig"; done
refused "a reused APK signed with another key" "$work/reused"

DWE_ANDROID_KEYSTORE="$(base64 -w0 "$work/debug.jks" | tr 'A-Za-z' 'N-ZA-Mn-za-m')" \
  refused "a keystore that is not one" "$work/good"
echo "dry run: the APK signing works"
