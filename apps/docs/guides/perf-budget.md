# The performance budget

The game should stay fast with hundreds of community species and mods, and the CI should say so when a change makes
it slower (decision D12). Three numbers are measured on every pull request and compared with main's:

| Test | What it measures | Unit | Margin |
|---|---|---|---|
| `perf.startup` | Wall time from starting `dwe-game` to its main menu, on Xvfb with the lavapipe software driver | calibrations | 40% |
| `perf.sim_frame` | CPU time of `dwe-sim` per battle frame: the battle scenario's duel on the stand-in content, 48 runs, seed 11, one thread | calibrations per million frames | 25% |
| `perf.species_memory` | Peak resident memory of `dwe-sim` with 1000 synthetic species installed (`--species`) | MiB | 10% |

A test fails when its number is more than its margin over main's number in
[`packages/testing/perf/baseline.json`](https://github.com/Indie-Modding-Games/dw-engine/blob/main/packages/testing/perf/baseline.json),
and its message names the metric, the number, main's number and the limit.

## How the noise is kept out

- Each number is the median of five runs after one warm-up run.
- Times are not kept in seconds: each run is divided by a fixed zlib workload measured on the same machine right
  before it (a *calibration*). A faster, slower or busier runner moves both alike, so main's number holds on any
  runner.
- A metric over its limit is measured a second round, and judged on the median of both rounds.
- The tests run alone (`RUN_SERIAL`), so other tests do not share the CPU.
- Memory needs no calibration: the peak resident size of the program, read from the operating system when it ends.

## The synthetic species

`packages/testing/perf/species_gen.py folders <out>` writes 1000 made-up species folders (`perf.s0000`…), as the
launcher installs them, with a `load_order.yaml` that turns them all on. They come in lines of five levels, each form
evolving from the one before, so the catalog has edges to resolve as well as rows. The model and icon are the sample
species' made-up files. `species_gen.py pack <out>` writes the same species as one mods pack, to measure a build that
predates species folders.

## Running it

```sh
PRESET=linux-clang-release packages/tooling/dev.sh shell -c 'ctest --preset linux-clang-release -L perf --output-on-failure'
```

The numbers are taken on an optimized build without sanitizers (`linux-clang-release`), as players get it: the `ci`
preset's sanitizers and `-O0` would measure the checks, not the game. In a `Debug` or sanitized build the same tests
take one sample of each metric and compare nothing, so the full `ctest` of `ci` keeps the harness working.

Or one metric with its numbers: `python3 -B packages/testing/perf/perf_budget.py measure startup --game <dwe-game>`
(`--sim <dwe-sim> --stand-in <folder>` for the other two; `--samples N` for more runs). Without Xvfb or lavapipe the
start is skipped, not failed. The CI's `perf` job builds the game and `dwe-sim` with that preset, runs the label and keeps each
measurement (`perf-<metric>.json`) as an artifact.

## Main's numbers

Measured on main at `dabec8638` (`linux-clang-release`, a 12-thread development machine, the median of three rounds
interleaved with `refactor/architecture`, which measured the same within 2.5%):

| Metric | Baseline | In seconds or bytes |
|---|---|---|
| `startup` | 1.136 calibrations | 0.59 s to the main menu on the stand-in content |
| `sim_frame` | 2.130 calibrations per million frames | 1.12 µs per battle frame |
| `species_memory` | 36.75 MiB | 10.7 MiB without species, so about 26 KiB per species |

## Updating the baseline

The baseline is main's. Update it when main gets faster, or when a change is slower on purpose and accepted:

1. Check out main (or the merge that changes the numbers) and build `game` and `sim_cli` with the
   `linux-clang-release` preset, configured as the `perf` job does
   (`-DVCPKG_TARGET_TRIPLET=x64-linux-libcxx-package -DVCPKG_MANIFEST_NO_DEFAULT_FEATURES=ON`).
2. Run, in the dev image:
   `python3 -B packages/testing/perf/perf_budget.py update startup sim_frame species_memory --game build/linux-clang-release/apps/game/dwe-game --sim build/linux-clang-release/apps/sim/dwe-sim --stand-in build/linux-clang-release/apps/sim/stand-in-content --commit $(git rev-parse --short HEAD)`
3. Commit `baseline.json` alone, saying why the numbers moved.

To change a margin, edit `MARGINS` in `perf_budget.py` and this page together.
