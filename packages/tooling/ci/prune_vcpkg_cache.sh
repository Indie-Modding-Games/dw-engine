#!/usr/bin/env bash
# Deletes from a vcpkg binary cache what the next run does not need, before CI saves it. A cache
# restored from an older key keeps every package it ever held and the new key saves them all again,
# so without this each change of the dependencies grows it, and the repository's cache space then
# evicts whole caches. Of the sources' downloads only the small ones stay (a source host that is
# down, lua.org, then stops only a run that has never downloaded it): the big ones (KTX, Slang, the
# OpenGL registry) come from GitHub and added about 0.5 GB to each cache, and vcpkg's own tools and
# git scratch folder are fetched again in seconds.
# Usage: packages/tooling/ci/prune_vcpkg_cache.sh [--shared <list>] <cache> [<build folder>...]
#   every vcpkg_installed/vcpkg/status under the build folders names the packages to keep (Abi:);
#   without build folders (a build that failed before installing them all) only the downloads go
#   --shared: a file listing package archives (paths under the cache folder) that another cache
#   restored and keeps; they go too, so the two caches do not hold the same packages
set -euo pipefail
usage="usage: prune_vcpkg_cache.sh [--shared <list>] <cache folder> [<build folder>...]"
shared=""
if [[ "${1:-}" == --shared ]]; then
  shared="${2:?$usage}"
  shift 2
fi
cache="${1:?$usage}"
shift
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

before="$(du -sm "$cache" | cut -f1)"
sizes() { echo "${before} MB -> $(du -sm "$cache" | cut -f1) MB"; }
if [[ -d "$cache/downloads" ]]; then
  rm -rf "$cache/downloads/tools" "$cache/downloads/git-tmp"
  find "$cache/downloads" -type f -size +20M -delete
fi
if [[ -n "$shared" && -s "$shared" ]]; then
  while IFS= read -r zip; do rm -f "$cache/$zip"; done <"$shared"
  echo "prune_vcpkg_cache: dropped the $(wc -l <"$shared") packages another cache keeps"
fi

if [[ $# -gt 0 ]]; then
  find "$@" -path '*/vcpkg_installed/vcpkg/status' -type f -exec grep -h '^Abi: ' {} + 2>/dev/null \
    | cut -d' ' -f2 | sort -u >"$work/keep" || true
fi
if [[ ! -s "$work/keep" ]]; then
  echo "prune_vcpkg_cache: no installed packages found: none deleted, $(sizes)"
  exit 0
fi

kept=0
deleted=0
while IFS= read -r -d '' zip; do
  if grep -qxF "$(basename "$zip" .zip)" "$work/keep"; then
    kept=$((kept + 1))
  else
    rm -f "$zip"
    deleted=$((deleted + 1))
  fi
done < <(find "$cache" -path "$cache/downloads" -prune -o -name '*.zip' -type f -print0)
find "$cache" -mindepth 1 -type d -empty -delete
echo "prune_vcpkg_cache: kept $kept packages, deleted $deleted, $(sizes)"
