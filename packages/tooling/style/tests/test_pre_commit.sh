#!/usr/bin/env bash
# Tests of the pre-commit hook (packages/tooling/hooks/pre-commit) in a scratch repository: with
# DWE_HOOK_RUNNER=direct it runs the formatters and linters found in PATH, the image's own when
# ctest runs in it, or skips the cases that need them where PATH has none (macOS); a stub docker
# stands for a host without Docker.
set -uo pipefail

# The user's and the system's git configuration stay out of the scratch repository.
export GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_NOSYSTEM=1

source_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../../.." && pwd)"
style_files=(.clang-format .editorconfig stylua.toml .luacheckrc .shellcheckrc
  packages/tooling/dev.sh packages/tooling/hooks/pre-commit packages/tooling/hooks/commit-msg
  packages/tooling/hooks/policy.sh packages/tooling/style/format_files.sh
  packages/tooling/style/lint_files.sh packages/tooling/style/wrap_comments.py
  packages/tooling/ci/module_lint_baseline.txt
  packages/tooling/packages.py packages/tooling/cmake/DweModule.cmake)
# Every ci check the hook may import, so a new helper module is never missing from the scratch repo.
for check_script in "$source_root"/packages/tooling/ci/*.py; do
  style_files+=("packages/tooling/ci/$(basename "$check_script")")
done
# The identity the hooks require (packages/tooling/hooks/policy.sh); test_policy_hooks.sh tests the
# policy.
identity=(-c user.name=Rivarux -c user.email=2211799+Rivarux@users.noreply.github.com)

failures=0
check() {
  local description="$1"
  shift
  if "$@"; then
    echo "ok: $description"
  else
    echo "FAILED: $description"
    failures=$((failures + 1))
  fi
}

scratch="$(mktemp -d)"
trap 'rm -rf "$scratch"' EXIT
repo="$scratch/repo"
mkdir -p "$repo"
for file in "${style_files[@]}"; do
  mkdir -p "$repo/$(dirname "$file")"
  cp "$source_root/$file" "$repo/$file"
done
git_in() { git -C "$repo" "${identity[@]}" "$@"; }
git_in init -q
git_in add -A
git_in commit -q --no-verify -m "The style tools"
"$repo/packages/tooling/dev.sh" setup-hooks >/dev/null
export DWE_HOOK_RUNNER=direct

commit() { git_in commit -q -s -m "$1" >"$scratch/commit.log" 2>&1; }
# commit_with <variable=value...>: a commit with the hook's environment changed.
commit_with() { env "$@" git -C "$repo" "${identity[@]}" \
  commit -q -s -m "With $*" >"$scratch/commit.log" 2>&1; }
committed() { git_in show "HEAD:$1"; }
same_text() { [[ "$1" == "$2" ]]; }
log_says() { grep -q "$1" "$scratch/commit.log"; }
fails() { ! "$@"; }
# report: the count of failures, or that all passed; fails when any failed.
report() {
  ((failures == 0)) || {
    echo "$failures failed"
    return 1
  }
  echo "all passed"
}

# DWE_SKIP_HOOK=1 skips the hook: one line, and the commit goes through unformatted.
mkdir -p "$repo/packages/engine"
printf 'int skipped() {\n        return 1;\n}\n' >"$repo/packages/engine/Skipped.cpp"
git_in add packages/engine/Skipped.cpp
check "with DWE_SKIP_HOOK=1 the commit passes" commit_with DWE_SKIP_HOOK=1
check "  with one line" test "$(wc -l <"$scratch/commit.log")" -eq 1
check "  that says so" log_says "DWE_SKIP_HOOK=1"
check "  unformatted" \
  same_text "$(committed packages/engine/Skipped.cpp)" $'int skipped() {\n        return 1;\n}'

# Without Docker the hook warns and lets the commit through, unformatted.
stubs="$scratch/stubs"
mkdir -p "$stubs"
printf '#!/bin/sh\nexit 1\n' >"$stubs/docker"
cp "$stubs/docker" "$stubs/sg"
chmod +x "$stubs/docker" "$stubs/sg"
printf 'int other() {\n        return 1;\n}\n' >"$repo/packages/engine/Other.cpp"
git_in add packages/engine/Other.cpp
without_docker() { PATH="$stubs:$PATH" DWE_HOOK_RUNNER="" "$@"; }
check "without Docker the commit passes" without_docker commit "No Docker"
check "  with a warning" log_says "Docker is not reachable"
check "  unformatted" \
  same_text "$(committed packages/engine/Other.cpp)" $'int other() {\n        return 1;\n}'

# An image without the formatters warns in one line, as without Docker, and lets the commit
# through: the stub docker answers, has the image and lacks two tools.
# shellcheck disable=SC2016 # the text of a stub that reads its own argument
printf '#!/bin/sh\n[ "$1" = run ] && printf "stylua shfmt "\nexit 0\n' >"$stubs/docker"
printf 'int lacking() {\n        return 1;\n}\n' >"$repo/packages/engine/Lacking.cpp"
git_in add packages/engine/Lacking.cpp
check "with an image without the formatters the commit passes" without_docker commit "No tools"
check "  with one line" test "$(wc -l <"$scratch/commit.log")" -eq 1
check "  that names the missing tools and the image that has them" \
  log_says "has no stylua shfmt, so .*DWE_IMAGE=dwe-dev-speed"
check "  unformatted" \
  same_text "$(committed packages/engine/Lacking.cpp)" $'int lacking() {\n        return 1;\n}'

# A docker that never answers counts as no Docker after the timeout, sg included.
printf '#!/bin/sh\nexec sleep 30\n' >"$stubs/docker"
cp "$stubs/docker" "$stubs/sg"
printf 'int hanging() {\n        return 1;\n}\n' >"$repo/packages/engine/Hanging.cpp"
git_in add packages/engine/Hanging.cpp
started=$SECONDS
check "with a docker that hangs the commit passes" \
  commit_with DWE_HOOK_DOCKER_TIMEOUT=1 PATH="$stubs:$PATH" DWE_HOOK_RUNNER=""
check "  with a warning" log_says "Docker is not reachable"
check "  within a few seconds" test $((SECONDS - started)) -lt 10

# The formatting and the lint run the formatters and linters found in PATH, the image's: where they
# are missing (macOS, or a host outside the image) those cases are skipped, as the hook itself skips
# them without Docker; the gate checks the same.
missing_tools=""
for tool in clang-format stylua shfmt luacheck shellcheck python3; do
  command -v "$tool" >/dev/null || missing_tools+=" $tool"
done
if [[ -n "$missing_tools" ]]; then
  echo "skipped: the formatting and lint cases, PATH has no$missing_tools (the image has them)"
  report
  exit
fi

# Only the staged C++, Lua and shell files are formatted, and they are committed formatted.
mkdir -p "$repo/packages/engine" "$repo/apps/game/scripts" "$repo/packages/tooling/tools" \
  "$repo/packages/content"
printf 'int answer() {\n        return 42;\n}\n' >"$repo/packages/engine/Answer.cpp"
printf 'local value = 1\nif value then\n        print(value)\nend\n' \
  >"$repo/apps/game/scripts/sample.lua"
printf '#!/usr/bin/env bash\nif true; then\n        echo staged\nfi\n' \
  >"$repo/packages/tooling/tools/staged.sh"
printf '#!/usr/bin/env bash\nif true; then\n        echo unstaged\nfi\n' \
  >"$repo/packages/tooling/tools/unstaged.sh"
printf 'keep\n        as is\n' >"$repo/packages/content/notes.txt"
unstaged_before="$(cat "$repo/packages/tooling/tools/unstaged.sh")"
git_in add packages/engine/Answer.cpp apps/game/scripts/sample.lua \
  packages/tooling/tools/staged.sh packages/content/notes.txt
check "a commit of unformatted staged files passes" commit "Unformatted files"
check "  the C++ file is committed formatted" \
  same_text "$(committed packages/engine/Answer.cpp)" $'int answer() {\n  return 42;\n}'
check "  the Lua file is committed formatted" \
  same_text "$(committed apps/game/scripts/sample.lua)" \
  $'local value = 1\nif value then\n  print(value)\nend'
check "  the shell file is committed formatted" \
  same_text "$(committed packages/tooling/tools/staged.sh)" \
  $'#!/usr/bin/env bash\nif true; then\n  echo staged\nfi'
check "  and nothing is left to stage" git_in diff --quiet
check "  a file that is not staged is not touched" \
  same_text "$(cat "$repo/packages/tooling/tools/unstaged.sh")" "$unstaged_before"
check "  a staged file of another kind is not touched" \
  same_text "$(committed packages/content/notes.txt)" $'keep\n        as is'

# A file with changes both staged and not is left as it is, in the index and in the working tree.
printf 'int answer() {\n        return 43;\n}\n' >"$repo/packages/engine/Answer.cpp"
git_in add packages/engine/Answer.cpp
printf '\n' >>"$repo/packages/engine/Answer.cpp"
staged_before="$(git_in show :packages/engine/Answer.cpp)"
working_before="$(cat "$repo/packages/engine/Answer.cpp")"
check "a partly staged file does not stop the commit" commit "Partly staged"
check "  it is named" \
  log_says "packages/engine/Answer.cpp has unstaged changes; not formatted or linted"
check "  the staged text is committed as it was" \
  same_text "$(committed packages/engine/Answer.cpp)" "$staged_before"
check "  and the working tree keeps its own" \
  same_text "$(cat "$repo/packages/engine/Answer.cpp")" "$working_before"
git_in reset -q --hard

# A staged file deleted in the working tree is left as it is.
printf 'int gone() {\n        return 0;\n}\n' >"$repo/packages/engine/Gone.cpp"
git_in add packages/engine/Gone.cpp
rm "$repo/packages/engine/Gone.cpp"
check "a staged file deleted in the working tree does not stop the commit" commit "Deleted"
check "  it is named" log_says "packages/engine/Gone.cpp is deleted in the working tree"
check "  and committed as staged" \
  same_text "$(committed packages/engine/Gone.cpp)" $'int gone() {\n        return 0;\n}'
git_in reset -q --hard

# Renamed files and names with spaces or non-ASCII letters are formatted under their new name.
git_in mv packages/engine/Answer.cpp packages/engine/Renamed.cpp
printf 'int renamed() {\n        return 2;\n}\n' >"$repo/packages/engine/Renamed.cpp"
mkdir -p "$repo/vendors/names"
printf 'int spaced() {\n        return 3;\n}\n' >"$repo/vendors/names/with space.cpp"
printf 'int accented() {\n        return 4;\n}\n' >"$repo/vendors/names/año.cpp"
git_in add packages/engine/Renamed.cpp "vendors/names/with space.cpp" vendors/names/año.cpp
check "a rename and unusual names pass" commit "Names"
check "  the renamed file is committed formatted" \
  same_text "$(committed packages/engine/Renamed.cpp)" $'int renamed() {\n  return 2;\n}'
check "  the name with a space too" \
  same_text "$(committed "vendors/names/with space.cpp")" $'int spaced() {\n  return 3;\n}'
check "  and the non-ASCII name" \
  same_text "$(committed vendors/names/año.cpp)" $'int accented() {\n  return 4;\n}'

# The hook formats itself while it runs: bash must not read on in the rewritten file.
# Rewritten in place, so the hook keeps its mode (macOS's sed has no -i without a suffix).
sed 's/^  local root dev image$/    local root dev image/' \
  "$repo/packages/tooling/hooks/pre-commit" >"$scratch/pre-commit"
cat "$scratch/pre-commit" >"$repo/packages/tooling/hooks/pre-commit"
git_in add packages/tooling/hooks/pre-commit
check "a commit of the hook itself, unformatted, passes" commit "The hook"
check "  without errors from the rewritten file" fails log_says "command not found\|syntax error"
check "  and commits it formatted" \
  same_text "$(committed packages/tooling/hooks/pre-commit)" \
  "$(cat "$source_root/packages/tooling/hooks/pre-commit")"
head_before="$(git_in rev-parse HEAD)"

# A lint error stops the commit, Lua and shell alike.
mkdir -p "$repo/packages/content/packs/test/ui"
printf 'undefined_function()\n' >"$repo/packages/content/packs/test/ui/broken.lua"
git_in add packages/content/packs/test/ui/broken.lua
check "a luacheck error stops the commit" fails commit "A Lua error"
check "  with the message" log_says "The commit stops"
check "  and names the error" log_says "undefined_function"
git_in rm -q --cached packages/content/packs/test/ui/broken.lua
# shellcheck disable=SC2016 # the text of a script with an unquoted argument
printf '#!/usr/bin/env bash\ncd $1\n' >"$repo/packages/tooling/tools/broken.sh"
git_in add packages/tooling/tools/broken.sh
check "a shellcheck error stops the commit" fails commit "A shell error"
check "  with the message" log_says "The commit stops"
check "  and names the error" log_says "SC2086"
git_in rm -q --cached packages/tooling/tools/broken.sh
unquoted_key="first-route"
# shellcheck disable=SC2016 # the text of a script that keeps a key without quotes
printf '#!/usr/bin/env bash\ndeclare -A routes=([%s]=second)\necho "${routes[@]}"\n' \
  "$unquoted_key" >"$repo/packages/tooling/tools/keys.sh"
git_in add packages/tooling/tools/keys.sh
check "an array key with hyphens and no quotes stops the commit" fails commit "An unquoted key"
check "  with the message" log_says "quote the array keys"
git_in rm -q --cached packages/tooling/tools/keys.sh
printf 'int* leak() {\n  return new int{1}; // NOLINT(cppcoreguidelines-owning-memory)\n}\n' \
  >"$repo/packages/engine/Leak.cpp"
git_in add packages/engine/Leak.cpp
check "a NOLINT after code stops the commit" fails commit "A trailing NOLINT"
check "  with the message" log_says "NOLINTNEXTLINE"
git_in rm -q --cached packages/engine/Leak.cpp
printf 'int counter = 0;\n' >"$repo/packages/engine/Counter.cpp"
git_in add packages/engine/Counter.cpp
check "a new file with a mutable global stops the commit" fails commit "A global"
check "  with the message" log_says "mutable globals and statics outside platform"
git_in rm -q --cached packages/engine/Counter.cpp
printf 'int loose() {\n  return 1;\n}\n' >"$repo/packages/engine/loose_name.cpp"
git_in add packages/engine/loose_name.cpp
check "a new C++ file not in PascalCase stops the commit" fails commit "A loose name"
check "  with the message" log_says "new or moved C++ files not in PascalCase"
git_in rm -q --cached packages/engine/loose_name.cpp
mkdir -p "$repo/extra"
printf 'notes\n' >"$repo/extra/notes.txt"
git_in add extra/notes.txt
check "a new folder at the root stops the commit" fails commit "A root folder"
check "  with the message" log_says "root entries besides apps, packages, vendors"
git_in rm -q --cached extra/notes.txt
check "  and nothing was committed" same_text "$(git_in rev-parse HEAD)" "$head_before"

report
