#!/usr/bin/env bash
# Signs the release's APKs with the release key (release.yml's publish job) and checks every one,
# reused ones too: Android updates an installed app only from an APK signed with the same key, and
# every CI run's debug key is a new one. Each APK must hold the game for its ABI and carry the
# release key's certificate alone; an APK with a .sig beside it was published before and is only
# checked.
#
# Usage: packages/tooling/ci/sign_apks.sh <folder with dwe-launcher_*_android-<abi>.apk>
# Environment: DWE_ANDROID_KEYSTORE (the keystore in base64, key alias dwe),
# DWE_ANDROID_KEYSTORE_PASSWORD, ANDROID_HOME (apksigner from its build-tools), keytool on the PATH.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
folder="${1:?usage: sign_apks.sh <folder>}"
android_home="${ANDROID_HOME:?set ANDROID_HOME to the Android SDK}"

[[ -n "${DWE_ANDROID_KEYSTORE:-}" && -n "${DWE_ANDROID_KEYSTORE_PASSWORD:-}" ]] || {
  echo "Set secrets.DWE_ANDROID_KEYSTORE and secrets.DWE_ANDROID_KEYSTORE_PASSWORD first" \
    "(https://docs.project-folder.com/architecture/android)" >&2
  exit 1
}
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
keystore="$work/android.jks"
printf '%s' "$DWE_ANDROID_KEYSTORE" | base64 -d >"$keystore" 2>/dev/null || {
  echo "secrets.DWE_ANDROID_KEYSTORE is not a keystore in base64" >&2
  exit 1
}
keytool -exportcert -keystore "$keystore" -storepass:env DWE_ANDROID_KEYSTORE_PASSWORD -alias dwe \
  -file "$work/android.cer" >/dev/null 2>&1 || {
  echo "The Android keystore has no key dwe, or its password is not" \
    "secrets.DWE_ANDROID_KEYSTORE_PASSWORD" >&2
  exit 1
}
certificate="$(sha256sum <"$work/android.cer" | cut -d' ' -f1)"
apksigner="$(find "$android_home/build-tools" -mindepth 2 -maxdepth 2 -name apksigner \
  | sort -V | tail -1)"
[[ -x "$apksigner" ]] || {
  echo "No apksigner in $android_home/build-tools" >&2
  exit 1
}

for abi in arm64:arm64-v8a x86_64:x86_64; do
  apks=("$folder"/dwe-launcher_*_android-"${abi%%:*}".apk)
  apk="${apks[0]}"
  [[ "${#apks[@]}" -eq 1 && -f "$apk" ]] || {
    echo "Expected one ${abi%%:*} APK: ${apks[*]}" >&2
    exit 1
  }
  python3 -B "$here/publish_checks.py" apk-files --apk "$apk" --abi "${abi#*:}"
  if [[ ! -f "$apk.sig" ]]; then
    "$apksigner" sign --ks "$keystore" --ks-key-alias dwe \
      --ks-pass env:DWE_ANDROID_KEYSTORE_PASSWORD --key-pass env:DWE_ANDROID_KEYSTORE_PASSWORD \
      --v4-signing-enabled false "$apk"
  fi
  certificates="$work/apk-certificates.txt"
  "$apksigner" verify --print-certs "$apk" >"$certificates" 2>&1 && verified=0 || verified=$?
  python3 -B "$here/publish_checks.py" apk-signers --certs "$certificates" \
    --expected "$certificate" --exit "$verified" || {
    echo "$apk is not signed with the release key alone (release key SHA-256 $certificate):" >&2
    cat "$certificates" >&2
    exit 1
  }
  echo "$(basename "$apk"): signed with the release key"
done
