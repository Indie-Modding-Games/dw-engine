#!/usr/bin/env bash
# Whether release.yml builds the launcher again or publishes the previous release's launcher files
# as they are (the same version, so installed launchers behave the same): prints "reuse" or
# "build", and why on the standard error. The files are reused only when
#   - nothing the launcher is built from changed since that release (its sources, its image, the
#     fonts and notices it carries and release.yml, where its build steps are);
#   - that release has every launcher file with its signature, and its latest.json has this
#     tauri.conf.json's version;
#   - its programs (the .deb's and the macOS bundle's) carry this run's gateway, public key, beta
#     key and links: they are repository variables and a secret, which git does not see. The
#     Windows program was built in the same run from the same values.
# With --android it decides the same for the Android APKs (android.yml), which also carry the game,
# dwx and the team's packs: their inputs are the launcher's and the game's and dwx's packages with
# what those depend on (packages/tooling/packages.py), their files the two APKs of this launcher
# version and their programs the launcher libraries inside them. The packs' data and the
# documentation are not inputs: the phone takes the release's packs from its android-aarch64
# package, so an APK with older packs inside still plays the new ones.
#
# Usage: packages/tooling/ci/launcher_reuse.sh [--android] <previous release's tag>
# Needs gh (GH_TOKEN), GITHUB_REPOSITORY, a checkout with the history, DWE_LAUNCHER_GATEWAY,
# DWE_LAUNCHER_PUBKEY, DWE_LAUNCHER_BETA_KEY and DWE_LAUNCHER_LINKS (empty when there are none).
set -euo pipefail
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
repo="${GITHUB_REPOSITORY:?set GITHUB_REPOSITORY to owner/name}"
android=false
[[ "${1:-}" != --android ]] || {
  android=true
  shift
}
previous="${1:-}"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

build() {
  echo "launcher_reuse: building the $($android && echo APKs || echo launcher): $*" >&2
  echo build
  exit 0
}

[[ -n "$previous" ]] || build "there is no earlier release"
git -C "$root" rev-parse -q --verify "refs/tags/$previous" >/dev/null \
  || git -C "$root" fetch -q --no-tags origin "refs/tags/$previous:refs/tags/$previous"
json_version() {
  python3 -c 'import json, sys; print(json.load(open(sys.argv[1]))["version"])' "$1"
}
version="$(json_version "$root/apps/launcher/src-tauri/tauri.conf.json")"
inputs=(apps/launcher ':(exclude)apps/launcher/src-tauri/tests' packages/content/packs/game/ui/fonts
  LICENSE packages/tooling/package/third_party_notices.py .github/workflows/release.yml)
if $android; then
  # The game, dwx and what they are built from (packages/tooling/packages.py), without their tests,
  # and what builds the APK around them.
  mapfile -t game < <(python3 "$root/packages/tooling/packages.py" inputs 'game...' 'dwx...')
  ((${#game[@]} > 0)) || build "packages/tooling/packages.py did not list the game's inputs"
  inputs+=("${game[@]}" ':(exclude,glob)**/tests/**' ':(exclude)packages/testing'
    ':(exclude)packages/content/packs' ':(exclude,glob)**/*.md'
    packages/tooling/android packages/tooling/stage_android_game.sh
    packages/tooling/package/cook_team_packs.sh .github/workflows/android.yml)
else
  inputs+=(packages/tooling/launcher.sh .devcontainer/launcher.Dockerfile)
fi
changed="$(git -C "$root" diff-tree -r --name-only "$previous" HEAD -- "${inputs[@]}")"
[[ -z "$changed" ]] || build "changed since $previous: $(head -5 <<<"$changed" | tr '\n' ' ')"

assets="$(gh release view "$previous" -R "$repo" --json assets --jq '.assets[].name')" \
  || build "cannot list $previous's files"
if $android; then
  files=("_${version}_android-arm64\.apk" "_${version}_android-x86_64\.apk")
else
  files=('_amd64\.AppImage' '_amd64\.deb' '_x64-setup\.exe' '_universal\.dmg' '\.app\.tar\.gz')
fi
for pattern in "${files[@]}"; do
  if [[ "$(grep -cE "^dwe-launcher.*$pattern\$" <<<"$assets")" != 1 ]] \
    || ! grep -qE "^dwe-launcher.*$pattern\.sig\$" <<<"$assets"; then
    build "$previous has no single signed launcher file like $pattern"
  fi
done

shopt -s nullglob
if $android; then
  # The names carry the launcher's version.
  gh release download "$previous" -R "$repo" -D "$work" -p "dwe-launcher_${version}_android-*.apk" \
    || build "cannot download $previous's APKs"
  for apk in "$work"/*.apk; do
    unzip -p "$apk" 'lib/*/libdwe_launcher.so' >"$apk.so" \
      || build "cannot unpack $(basename "$apk")"
  done
  programs=("$work"/*.apk.so)
else
  gh release download "$previous" -R "$repo" -D "$work" -p latest.json -p 'dwe-launcher*.deb' \
    -p 'dwe-launcher*.app.tar.gz' || build "cannot download $previous's launcher files"
  previous_version="$(json_version "$work/latest.json")"
  [[ "$version" == "$previous_version" ]] \
    || build "the launcher is $version, $previous has $previous_version"
  mkdir -p "$work/deb" "$work/mac"
  if ! { dpkg-deb --fsys-tarfile "$work"/*.deb | tar -x -C "$work/deb" --wildcards '*/bin/*'; } \
    || ! tar -xzf "$work"/*.app.tar.gz -C "$work/mac" --wildcards '*/Contents/MacOS/*'; then
    build "cannot unpack $previous's .deb or macOS bundle"
  fi
  programs=("$work"/deb/usr/bin/* "$work"/mac/*/Contents/MacOS/*)
fi
public_key="$(printf '%s' "${DWE_LAUNCHER_PUBKEY:-}" | tr -d '[:space:]')"
values=(gateway "${DWE_LAUNCHER_GATEWAY:-}" "public key" "$public_key"
  "beta key" "${DWE_LAUNCHER_BETA_KEY:-}" links "${DWE_LAUNCHER_LINKS:-}")
((${#programs[@]} >= 2)) || build "no launcher program found in $previous's files"
for program in "${programs[@]}"; do
  for ((i = 0; i < ${#values[@]}; i += 2)); do
    what="${values[i]}"
    value="${values[i + 1]}"
    # The links are optional; the others are checked before this runs.
    [[ -n "$value" || "$what" == links ]] || build "no $what to compare with"
    [[ -z "$value" ]] || grep -q -a -F -e "$value" "$program" \
      || build "$previous's $(basename "$program") does not have this run's $what"
  done
done
echo "launcher_reuse: reusing $previous's $($android && echo APKs || echo launcher) $version:" \
  "unchanged, same values built in" >&2
echo reuse
