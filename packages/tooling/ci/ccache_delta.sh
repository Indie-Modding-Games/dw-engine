#!/usr/bin/env bash
# A pull request's own compiler cache entries, kept apart from main's (apps/docs/contributing.md).
#
#   ccache_delta.sh merge <cache> <delta>
#       lists the entries of <cache> (main's, just restored) and copies the entries of <delta> (the
#       pull request's, from its previous run) into it
#   ccache_delta.sh split <cache> <delta>
#       copies into <delta> the entries of <cache> this job wrote or hit that main's copy did not
#       have
#
# ccache updates an entry's modification time on every hit, so the entries newer than the stamp
# merge leaves are the ones this job used. Works with the BSD tools of macOS too.
set -euo pipefail
export LC_ALL=C

command="${1:?usage: ccache_delta.sh merge|split <cache> <delta>}"
mkdir -p "${2:?the compiler cache folder}" "${3:?the pull request entries folder}"
cache="$(cd "$2" && pwd)"
delta="$(cd "$3" && pwd)"
main_list="$cache.main-entries"
stamp="$cache.stamp"

entries() {
  (cd "$1" && find . -type f -name '*[RM]' ! -path './tmp/*' ! -path './lock/*' | sed 's|^\./||')
}

case "$command" in
  merge)
    entries "$cache" | sort >"$main_list"
    entries "$delta" | rsync -a --files-from=- "$delta/" "$cache/"
    touch "$stamp"
    echo "ccache_delta: main $(wc -l <"$main_list" | tr -d ' ') entries," \
      "pull request $(entries "$delta" | wc -l | tr -d ' ')"
    ;;
  split)
    [[ -f "$stamp" && -f "$main_list" ]] || {
      echo "ccache_delta: no merge in this job" >&2
      exit 1
    }
    find "$delta" -mindepth 1 -delete
    (cd "$cache" && find . -type f -name '*[RM]' -newer "$stamp" ! -path './tmp/*') \
      | sed 's|^\./||' | sort | comm -23 - "$main_list" >"$cache.pr-entries"
    rsync -a --files-from="$cache.pr-entries" "$cache/" "$delta/"
    echo "ccache_delta: $(wc -l <"$cache.pr-entries" | tr -d ' ') entries of this pull request" \
      "($(du -sh "$delta" | cut -f1))"
    ;;
  *)
    echo "ccache_delta: merge or split, not $command" >&2
    exit 1
    ;;
esac
