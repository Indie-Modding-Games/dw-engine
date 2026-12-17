#!/usr/bin/env bash
# Adds computers to a published release (release.yml's publish-mac and publish-android,
# promote.yml): signs their files and writes the release's game-manifest.json and latest.json with
# them added, in <dist>, checked; packages/tooling/ci/release_join.py upload then sends them, the
# game manifest last. A computer the release already names (a re-run after it joined) is left as
# it is.
#   mac      the Macs of PLATFORMS from <artifacts>/game-<platform>/, with the launcher's
#            universal bundle: the release's own when it has one, else <artifacts>/launcher-macos/;
#   android  the APKs in <artifacts>/launcher-android/ (signed with the release key by
#            sign_apks.sh) and the phone's packs, taken from the release's Linux package.
#
# Usage: packages/tooling/ci/join_release.sh mac|android <artifacts> <dist>
# Environment: TAG, GITHUB_REPOSITORY, GH_TOKEN, PLATFORMS (mac), the signing key
# (TAURI_SIGNING_PRIVATE_KEY, TAURI_SIGNING_PRIVATE_KEY_PASSWORD) and RUNNER_TEMP/key.pub (the
# release-signer action writes both the signer and the key).
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
tools="$here/.."
mode="${1:?usage: join_release.sh mac|android <artifacts> <dist>}"
artifacts="${2:?artifacts folder}"
dist="${3:?dist folder}"
tag="${TAG:?set TAG}"
repo="${GITHUB_REPOSITORY:?set GITHUB_REPOSITORY}"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
released="$work/released.txt"

python3 -B "$here/release_join.py" fetch --tag "$tag" --dir "$dist" --released "$released"
# json_get FILE KEY...: the value at those keys; an object prints its keys.
json_get() {
  python3 - "$@" <<'PY'
import json, sys
value = json.load(open(sys.argv[1]))
for key in sys.argv[2:]:
    value = value[key]
print(" ".join(value) if isinstance(value, dict) else value)
PY
}
manifest="$dist/game-manifest.json"
version="$(json_get "$manifest" version)"
commit="$(json_get "$manifest" commit)"
has() {
  python3 "$tools/package/release_manifest.py" has-package --manifest "$manifest" "$1"
}
url() {
  printf 'https://github.com/%s/releases/download/%s/%s' "$repo" "$tag" "$1"
}
sign_new() {
  local file
  for file in "$@"; do
    [[ -f "$file" && ! -f "$file.sig" ]] || continue
    "$tools/launcher.sh" sign "$file"
  done
}
shopt -s nullglob
# The universal macOS bundle updates the launcher on both Macs, even before a Mac's game
# package joins.
MACS="darwin-aarch64 darwin-x86_64"

added=()
case "$mode" in
  mac)
    for platform in ${PLATFORMS:?set PLATFORMS}; do
      if has "$platform"; then
        echo "join_release: $tag already has $platform"
        continue
      fi
      tarballs=("$artifacts/game-$platform"/dwe-beta-*-"$platform".tar.xz)
      ((${#tarballs[@]} == 1)) || {
        echo "join_release: expected one package for $platform: ${tarballs[*]}" >&2
        exit 1
      }
      "$tools/package_release.sh" --platform "$platform" --tarball "${tarballs[0]}" \
        --version "$version" --commit "$commit" --out "$dist"
      added+=("$platform")
    done
    if ((${#added[@]})); then
      bundle="$(grep -E '^dwe-launcher.*\.app\.tar\.gz$' "$released" || true)"
      if [[ -n "$bundle" ]]; then
        gh release download "$tag" -R "$repo" -p "$bundle.sig" -D "$work"
        signature="$work/$bundle.sig"
      else
        cp "$artifacts"/launcher-macos/* "$dist/"
        sign_new "$dist"/*.dmg "$dist"/*.app.tar.gz
        bundles=("$dist"/*.app.tar.gz)
        ((${#bundles[@]} == 1)) || {
          echo "join_release: expected one macOS bundle: ${bundles[*]}" >&2
          exit 1
        }
        bundle="$(basename "${bundles[0]}")"
        signature="${bundles[0]}.sig"
      fi
      keys=()
      for platform in $MACS; do
        keys+=(--platform "$platform" "$signature" "$(url "$bundle")")
      done
      launcher_version="$(json_get "$dist/latest.json" version)"
      python3 "$tools/package/release_manifest.py" launcher --version "$launcher_version" \
        --merge "$dist/latest.json" "${keys[@]}" >"$work/latest.json"
      mv "$work/latest.json" "$dist/latest.json"
    fi
    ;;
  android)
    if has android-aarch64; then
      echo "join_release: $tag already has android-aarch64"
    else
      linux="$(json_get "$manifest" packages linux-x86_64 asset)"
      gh release download "$tag" -R "$repo" -p "$linux" -D "$artifacts/release-linux" --clobber
      "$tools/package_release.sh" --platform android-aarch64 \
        --packs-from "$artifacts/release-linux/$linux" --version "$version" --commit "$commit" \
        --out "$dist"
      cp "$artifacts"/launcher-android/*.apk "$dist/"
      sign_new "$dist"/*.apk
      added+=(android-aarch64)
    fi
    ;;
  *)
    echo "join_release: unknown mode $mode" >&2
    exit 2
    ;;
esac

if ((${#added[@]} == 0)); then
  echo "join_release: nothing to add to $tag"
  exit 0
fi
platform_args=()
packaged="$(json_get "$manifest" packages)"
for key in $packaged; do
  if [[ "$key" == android-aarch64 ]]; then
    platform_args+=(--packs-only "$key")
  else
    platform_args+=(--platform "$key")
  fi
done
for key in $(json_get "$dist/latest.json" platforms); do
  if [[ " $MACS " == *" $key "* && " $packaged " != *" $key "* ]]; then
    platform_args+=(--launcher-only "$key")
  fi
done
python3 "$tools/package/release_manifest.py" check --folder "$dist" \
  --pubkey "${RUNNER_TEMP:?set RUNNER_TEMP}/key.pub" "${platform_args[@]}" \
  --latest "$dist/latest.json" \
  --repo "$repo" --commit "$commit" --released "$released"
"$here/no_disc_data_check.sh" "$dist"
echo "join_release: $tag gets ${added[*]}"
{
  echo "## $tag: ${added[*]} added"
  echo
  echo '```'
  find "$dist" -maxdepth 1 -type f -printf '%12s  %f\n' | sort -k2
  echo '```'
} >>"${GITHUB_STEP_SUMMARY:-/dev/null}"
