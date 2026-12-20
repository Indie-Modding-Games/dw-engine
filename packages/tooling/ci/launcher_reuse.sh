#!/usr/bin/env bash
# Where release.yml takes the launcher it ships (built in the dw-launcher repository, of the version
# packages/tooling/package/launcher-version names): prints "reuse" or "fetch", and why on the
# standard error.
#   reuse  the previous release's launcher files, already signed: it has every one of them (the
#          desktop installers, the macOS bundle and the APKs) with its signature, its latest.json
#          has the pinned version, and its programs carry this run's gateway, public key, beta key
#          and links (repository variables and a secret, which git does not see);
#   fetch  dw-launcher's release v<version>, unsigned: the publish jobs sign it.
# With --check <folder> it checks fetched files instead: the programs in <folder>/launcher-*/ (the
# .deb's, the macOS bundle's, the APKs' launcher libraries) carry this run's values, and the files
# are of the pinned version.
#
# Usage: packages/tooling/ci/launcher_reuse.sh <previous release's tag>
#        packages/tooling/ci/launcher_reuse.sh --check <folder>
# Needs gh (GH_TOKEN), GITHUB_REPOSITORY, DWE_LAUNCHER_GATEWAY, DWE_LAUNCHER_PUBKEY,
# DWE_LAUNCHER_BETA_KEY and DWE_LAUNCHER_LINKS (empty when there are none).
set -euo pipefail
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
version="$(tr -d '[:space:]' <"$root/packages/tooling/package/launcher-version")"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
shopt -s nullglob

fetch() {
  echo "launcher_reuse: fetching dw-launcher v$version: $*" >&2
  echo fetch
  exit 0
}

# unpack <folder> <into>: the launcher programs inside the files of <folder>.
unpack() {
  local file
  mkdir -p "$2"
  for file in "$1"/*.deb; do
    dpkg-deb --fsys-tarfile "$file" | tar -x -C "$2" --wildcards '*/bin/*' || return 1
  done
  for file in "$1"/*.app.tar.gz; do
    tar -xzf "$file" -C "$2" --wildcards '*/Contents/MacOS/*' || return 1
  done
  for file in "$1"/*.apk; do
    unzip -p "$file" 'lib/*/libdwe_launcher.so' >"$2/$(basename "$file").so" || return 1
  done
}

# missing_value <program>...: the first of this run's values a program lacks, if any.
missing_value() {
  local public_key program i what value
  public_key="$(printf '%s' "${DWE_LAUNCHER_PUBKEY:-}" | tr -d '[:space:]')"
  local values=(gateway "${DWE_LAUNCHER_GATEWAY:-}" "public key" "$public_key"
    "beta key" "${DWE_LAUNCHER_BETA_KEY:-}" links "${DWE_LAUNCHER_LINKS:-}")
  for program in "$@"; do
    for ((i = 0; i < ${#values[@]}; i += 2)); do
      what="${values[i]}"
      value="${values[i + 1]}"
      # The links are optional; the others are checked before this runs.
      if [[ -z "$value" && "$what" != links ]]; then
        echo "no $what to compare with"
        return
      fi
      if [[ -n "$value" ]] && ! grep -q -a -F -e "$value" "$program"; then
        echo "$(basename "$program") does not have this run's $what"
        return
      fi
    done
  done
}

if [[ "${1:-}" == --check ]]; then
  folder="${2:?usage: launcher_reuse.sh --check <folder>}"
  files=("$folder"/launcher-*/dwe-launcher*)
  ((${#files[@]} > 0)) || {
    echo "launcher_reuse: no launcher files in $folder" >&2
    exit 1
  }
  for file in "${files[@]}"; do
    [[ "$file" == *.sig || "$file" == *.app.tar.gz || "$(basename "$file")" == *"$version"* ]] || {
      echo "launcher_reuse: $(basename "$file") is not of the launcher $version" >&2
      exit 1
    }
  done
  programs=()
  for dir in "$folder"/launcher-*/; do
    unpack "$dir" "$work/$(basename "$dir")" || {
      echo "launcher_reuse: cannot unpack $dir" >&2
      exit 1
    }
    programs+=("$work/$(basename "$dir")"/usr/bin/* "$work/$(basename "$dir")"/*/Contents/MacOS/*
    "$work/$(basename "$dir")"/*.so)
  done
  ((${#programs[@]} > 0)) || {
    echo "launcher_reuse: no launcher program in $folder" >&2
    exit 1
  }
  why="$(missing_value "${programs[@]}")"
  [[ -z "$why" ]] || {
    echo "launcher_reuse: $why" >&2
    exit 1
  }
  echo "launcher_reuse: ${#programs[@]} launcher programs of $version carry this run's values"
  exit 0
fi

repo="${GITHUB_REPOSITORY:?set GITHUB_REPOSITORY to owner/name}"
previous="${1:-}"
[[ -n "$previous" ]] || fetch "there is no earlier release"
assets="$(gh release view "$previous" -R "$repo" --json assets --jq '.assets[].name')" \
  || fetch "cannot list $previous's files"
for pattern in '_amd64\.AppImage' '_amd64\.deb' '_x64-setup\.exe' '_universal\.dmg' \
  '\.app\.tar\.gz' "_${version}_android-arm64\.apk" "_${version}_android-x86_64\.apk"; do
  if [[ "$(grep -cE "^dwe-launcher.*$pattern\$" <<<"$assets")" != 1 ]] \
    || ! grep -qE "^dwe-launcher.*$pattern\.sig\$" <<<"$assets"; then
    fetch "$previous has no single signed launcher file like $pattern"
  fi
done
gh release download "$previous" -R "$repo" -D "$work/files" -p latest.json -p 'dwe-launcher*.deb' \
  -p 'dwe-launcher*.app.tar.gz' -p "dwe-launcher_${version}_android-*.apk" \
  || fetch "cannot download $previous's launcher files"
shipped="$(python3 -c 'import json, sys; print(json.load(open(sys.argv[1]))["version"])' \
  "$work/files/latest.json")"
[[ "$shipped" == "$version" ]] || fetch "$previous ships the launcher $shipped, not $version"
unpack "$work/files" "$work/programs" || fetch "cannot unpack $previous's launcher files"
programs=("$work"/programs/usr/bin/* "$work"/programs/*/Contents/MacOS/* "$work"/programs/*.so)
((${#programs[@]} >= 3)) || fetch "no launcher programs found in $previous's files"
why="$(missing_value "${programs[@]}")"
[[ -z "$why" ]] || fetch "$previous's $why"
echo "launcher_reuse: reusing $previous's launcher $version: the same version and values" >&2
echo reuse
