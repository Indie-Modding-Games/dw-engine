#!/usr/bin/env bash
# Packs what the tests of a build folder need to run on another machine with the same checkout
# (ci.yml's linux job, for its linux-test machines): the build folder without the objects, the
# static libraries, the dependency files and the dependencies' build trees and headers, plus a
# folder of its own (the test parts). Paths stay relative to the repository, as ctest names them.
#
# Usage: packages/tooling/ci/pack_tests.sh <build folder> <extra folder> <archive.tar.zst>
set -euo pipefail
build="${1:?build folder}"
extra="${2:?extra folder}"
archive="${3:?archive}"
list="$(mktemp)"
trap 'rm -f "$list"' EXIT

find "$build" \( -path "$build/vcpkg_buildtrees" -o -path "$build/vcpkg_installed/vcpkg" \
  -o -path "$build/vcpkg_installed/*/include" -o -path "$build/vcpkg_installed/*/debug" \
  -o -path "$build/Testing" -o -name '*.dir' \) -prune \
  -o \( -type f -o -type l \) ! -name '*.o' ! -name '*.a' ! -name '.ninja_*' ! -name '*.d' \
  ! -name compile_commands.json -print0 >"$list"
find "$extra" \( -type f -o -type l \) -print0 >>"$list"
tar --null -T "$list" -I 'zstd -T0 -3' -cf "$archive"
echo "pack_tests: $(tr -cd '\0' <"$list" | wc -c) files, $(du -h "$archive" | cut -f1) in $archive"
