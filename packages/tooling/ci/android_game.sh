#!/usr/bin/env bash
# Whether release.yml builds the Android game bundle (android.yml,
# dwe-android-game-<version>.tar.xz, which dw-launcher's APKs carry): prints "build" or "skip",
# and why on the standard error. It is built when the game, dwx or what builds the bundle changed
# since the newest release that has one (packages/tooling/packages.py lists their inputs). The
# packs' data, the tests and the documentation are not inputs: the phone takes the release's packs
# from its android-aarch64 package.
#
# Usage: packages/tooling/ci/android_game.sh
# Needs gh (GH_TOKEN), GITHUB_REPOSITORY and a checkout with the history.
set -euo pipefail
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
repo="${GITHUB_REPOSITORY:?set GITHUB_REPOSITORY to owner/name}"

build() {
  echo "android_game: building the Android game: $*" >&2
  echo build
  exit 0
}

last=""
tags="$(gh release list -R "$repo" --exclude-drafts --limit 30 --json tagName --jq '.[].tagName')"
for tag in $tags; do
  if gh release view "$tag" -R "$repo" --json assets --jq '.assets[].name' \
    | grep -qE '^dwe-android-game-.*\.tar\.xz$'; then
    last="$tag"
    break
  fi
done
[[ -n "$last" ]] || build "no recent release has one"
git -C "$root" rev-parse -q --verify "refs/tags/$last" >/dev/null \
  || git -C "$root" fetch -q --no-tags origin "refs/tags/$last:refs/tags/$last"
mapfile -t game < <(python3 "$root/packages/tooling/packages.py" inputs 'game...' 'dwx...')
((${#game[@]} > 0)) || build "packages/tooling/packages.py did not list the game's inputs"
changed="$(git -C "$root" diff-tree -r --name-only "$last" HEAD -- "${game[@]}" \
  ':(exclude,glob)**/tests/**' ':(exclude)packages/testing' ':(exclude)packages/content/packs' \
  ':(exclude,glob)**/*.md' packages/tooling/android packages/tooling/stage_android_game.sh \
  packages/tooling/package/cook_team_packs.sh .github/workflows/android.yml)"
[[ -z "$changed" ]] || build "changed since $last: $(head -5 <<<"$changed" | tr '\n' ' ')"
echo "android_game: $last's bundle is still the game's" >&2
echo skip
