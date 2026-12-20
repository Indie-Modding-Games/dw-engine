# How to contribute

## Before you start

1. Read the [documentation home page](index.md) and the page for your role.
2. Read the [legal asset policy](legal/assets.md). It is not optional: a single file from the original game in the
   repository puts the whole project at risk.

## Workflow

- **A single branch, `main`.** Work starts from a branch off `main` and goes into `main` through a pull request. The
  merge is always a *squash*: one commit per pull request, with the pull request title as the message (write it like
  a commit). The branch is deleted automatically on merge.
- **A pull request is a batch.** Each pull request groups several functions and fixes that are already tested, not one
  per small fix: every merge publishes a test release, so one pull request is one release. Inside the branch there can
  be as many commits as needed; the pull request description lists what it brings.
- **Checks** (`.github/workflows/ci.yml`). `main` requires a single check, `checks`, which passes when every job
  below passed or had nothing to do, and pull requests go in through GitHub's **merge queue**: it squashes the pull
  request onto the newest `main`, runs the required jobs on that commit and merges it only if they pass, so a pull
  request no longer has to be brought up to date by hand. What runs when:

  | When | What runs |
  |---|---|
  | Draft pull request | `linux`: format and lint of the changed files and the debug build (warnings as errors) of the packages the change reaches; `linux-test (1..6)`: their tests, in six parts on six machines; `launcher` and `mapper` when those changed |
  | Pull request ready for review | the same, plus `windows` (the build cross-compiled with clang-cl, tests built but not run), `launcher-version`, `android-configure` when a CMake file, the presets or the dependencies change, the whole `android` workflow when Android's inputs change, `launcher (windows)` and `release-dry-run` when the launcher or the release scripts change, and `perf` when the change touches what it measures or carries the `perf` label |
  | Merge queue | `package (<computer>)`: the release's game packages for Linux and Windows, and Apple silicon macOS when the change touches the macOS build (the merge publishes those same files), and `launcher-version`. `linux` and `linux-test` run again on the squashed commit only when no run of the pull request passed that very tree (main moved since); `windows` only when no Windows package is built |
  | Every night (and by hand) | everything on `main`: every test, `perf`, and the launcher's and map editor's checks |
  | Every Monday | `platform-check.yml` (clang-tidy, the documentation site, the tests on a real Windows) and `release.yml`'s full build without publishing, the Intel Mac included |

  A pull request that only touches documentation builds nothing: its jobs show as skipped, which counts as passed.
  `linux` and `windows` build and test only the packages the change touches and the ones that depend on them
  (`packages/tooling/packages.py affected`); everything when it touches a global input (the build, the toolchain,
  `packages/testing/`), `ci.yml` or the scripts that build and split its tests, or carries the `full-ci` label. A
  change only to the release and packaging scripts runs just their own tests (the `repo` package and `launcher`). The
  content packs' data is not a global input: a change there runs the packages that read the packs. A change that
  cannot alter what a screen shows runs only the first slice of the `ui` tests (`packages.py ui-tests`). Pull requests
  and the merge queue compile in unity batches (`DWE_UNITY`), the night each source on its own; no run keeps a compiler
  cache, since ccache caches nothing with the precompiled headers.
  The Intel Mac game is never built for a pull request or in the merge queue: only in the full builds (by hand and
  every Monday) and when a prerelease is promoted to stable
  ([Publishing a release](modules/apps/launcher.md#publishing-a-release)). The launcher still updates on Intel Macs from
  every prerelease (the macOS bundle is universal) and keeps the newest game that has an Intel package.
- **Test parts.** `linux` builds once and `linux-test` runs the tests on six machines at once.
  `packages/tooling/ci/test_shards.py` deals the tests into the parts by the seconds each took on a runner
  (`packages/tooling/ci/test_timings.json`), longest first, and checks that every test runs exactly once. A long test
  suite is split in slices (`TEST_SHARDS` in its CMake call) so no single entry holds a part back. Every part keeps
  its JUnit file for 30 days (artifact `test-times-<n>`); to refresh the timings, download them from a recent run and
  run `packages/tooling/ci/test_shards.py timings --junit junit-1.xml ... --junit junit-6.xml > new.json`, then
  replace `packages/tooling/ci/test_timings.json` with `new.json` (it starts from the current file).
  `packages/tooling/ci/ci_minutes.py` reports how long the workflows took from GitHub's run history (wall minutes,
  the slowest job, runner minutes per run).
- **Runs GitHub never started:** when a `Release` or `Platform check` run fails only because a hosted runner was never
  acquired (the annotation "The job was not acquired by Runner", common on macOS), `rerun.yml` waits five minutes and
  re-runs its failed jobs, up to two times (`packages/tooling/ci/rerun_unstarted.py`). A publish that failed only
  because such a job left a computer missing counts as part of it; any other failure is never re-run.
- **Releases:** every merge into `main` publishes a test release on its own (the launcher's "Testing" channel); one that
  has already been tested is promoted to stable by hand, with the same files. An urgent fix follows the same path.
  Details in [Publishing a release](modules/apps/launcher.md#publishing-a-release).
- **Commits:** [Conventional Commits](https://www.conventionalcommits.org/en/v1.0.0/), `type(scope): what changes` (see
  [commit conventions](conventions/commits.md)).

## A PR is done when

- it passes the required checks; locally, `packages/tooling/dev.sh check-commit` builds and runs the tests and
  `packages/tooling/dev.sh check-full` adds format, lint, clang-tidy and the documentation site
  ([Setting up the environment](getting-started/setup.md#check-before-a-pr)); while you work,
  `packages/tooling/dev.sh test --affected` runs only the tests of the packages you touched and of those that depend on them,
  and `packages/tooling/dev.sh test --filter <package>` those of one package ([build and test a package](getting-started/setup.md#build-and-test-one-package));
- the launcher it ships only changes through `packages/tooling/package/launcher-version`
  ([Shipping a new launcher](modules/apps/launcher.md#shipping-a-new-launcher));
- it brings tests for the behavior it changes;
- it **updates `apps/docs/`** if an architecture, an API, a format or a rule changes;
- it brings an ADR if it makes an architecture decision (see [how ADRs work](adr/index.md));
- it adds no original asset ([legal policy](legal/assets.md)).

## Language

- Code, identifiers, comments and commit messages: **English**.
- Documentation: **English**, with the Spanish translation in `apps/docs/es/` (same file names and headings).

## Code comments

Keep comments in code rare: the docs explain how things work. No file or function header comments, no decomp or issue
citations and no step-by-step narration; a short line is fine only where the code would mislead without its "why".
