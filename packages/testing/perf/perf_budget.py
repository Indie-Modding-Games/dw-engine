#!/usr/bin/env python3
"""The performance budget (apps/docs/guides/perf-budget.md): start to the main menu, the simulator's frame time and
the memory with 1000 synthetic species, compared with main's numbers in baseline.json.

    perf_budget.py check <metric>... [programs]    fails (exit 1) when a metric is over its baseline plus margin
    perf_budget.py measure <metric>... [programs]  prints the numbers, compares nothing
    perf_budget.py update <metric>... [programs]   writes the numbers into baseline.json (run on main)

    programs: --game <dwe-game> --sim <dwe-sim> --stand-in <sim stand-in content> [--content <folder>]
              [--species-shape folders|pack] [--samples N] [--json <file>]

Each number is the median of --samples runs after one warm-up. Each time is divided by a fixed zlib workload measured
on the same machine right before it, so the baseline holds on a faster or slower runner. A metric over its limit is
measured once more and judged on the median of both rounds, so one noisy run does not fail the build.
"""

from __future__ import annotations

import argparse
import json
import statistics
import sys
import tempfile
from collections.abc import Callable
from pathlib import Path

import perf_probes
import species_gen

BASELINE = Path(__file__).resolve().parent / "baseline.json"
SKIPPED = 77
SPECIES_COUNT = 1000
# Over how much of main's number a metric fails, and in what unit it is kept.
MARGINS = {"startup": 0.40, "sim_frame": 0.25, "species_memory": 0.10}
UNITS = {"startup": "calibrations", "sim_frame": "calibrations per million frames", "species_memory": "MiB"}
SCALE = {"startup": 1.0, "sim_frame": 1e6, "species_memory": 1.0}


def sampler(metric: str, args: argparse.Namespace, programs: perf_probes.Programs, folder: Path):
    """The function that takes one sample of a metric, and the one that cleans up after it."""
    if metric == "startup":
        return perf_probes.startup_runner(programs)
    if metric == "sim_frame":
        return (lambda: perf_probes.sim_frame_seconds(programs)), (lambda: None)
    species = folder / "species"
    species_gen.main([args.species_shape, str(species), "--count", str(SPECIES_COUNT)])
    return (lambda: perf_probes.species_memory_mib(programs, species, args.species_shape)), (lambda: None)


def samples(take: Callable[[], float], count: int) -> list[tuple[float, float]]:
    """count samples after a warm-up, each with a calibration taken right before it, so both see the same load."""
    take()
    return [(perf_probes.calibrate(), take()) for _ in range(count)]


def normalized(metric: str, pairs: list[tuple[float, float]]) -> float:
    if metric == "species_memory":
        return statistics.median(raw for _, raw in pairs) * SCALE[metric]
    return statistics.median(raw / calibration for calibration, raw in pairs) * SCALE[metric]


def measure(metric: str, args: argparse.Namespace, programs: perf_probes.Programs, rounds: int = 1) -> dict:
    with tempfile.TemporaryDirectory(prefix="dwe-perf-") as folder:
        take, close = sampler(metric, args, programs, Path(folder))
        try:
            pairs = [pair for _ in range(rounds) for pair in samples(take, args.samples)]
        finally:
            close()
    raw = [value for _, value in pairs]
    return {
        "value": round(normalized(metric, pairs), 4),
        "unit": UNITS[metric],
        "raw_median": statistics.median(raw),
        "raw": raw,
        "calibration_seconds": round(statistics.median(calibration for calibration, _ in pairs), 4),
    }


def judge(metric: str, result: dict, baseline: dict) -> str | None:
    """None when the metric is within its budget, else why not."""
    if metric not in baseline:
        return f"{metric}: no baseline; run `perf_budget.py update {metric}` on main"
    base = baseline[metric]["value"]
    limit = base * (1 + MARGINS[metric])
    if result["value"] <= limit:
        return None
    over = (result["value"] / base - 1) * 100
    return (
        f"{metric}: {result['value']:.3f} {UNITS[metric]} is {over:.0f}% over main's {base:.3f} "
        f"(limit {limit:.3f}, margin {MARGINS[metric] * 100:.0f}%)"
    )


def check(metric: str, args: argparse.Namespace, programs: perf_probes.Programs, baseline: dict) -> dict:
    result = measure(metric, args, programs)
    if judge(metric, result, baseline) is not None:
        print(f"{metric}: over its limit, measuring a second round", flush=True)
        result = measure(metric, args, programs, rounds=2)
    result["problem"] = judge(metric, result, baseline)
    return result


def report(metric: str, result: dict, baseline: dict) -> None:
    base = baseline.get(metric, {}).get("value")
    against = f" (main {base:.3f}, limit +{MARGINS[metric] * 100:.0f}%)" if base else ""
    print(f"{metric}: {result['value']:.3f} {result['unit']}{against}; raw median {result['raw_median']:.6g}")


def write_baseline(results: dict, baseline: dict, commit: str) -> None:
    for metric, result in results.items():
        baseline[metric] = {
            "value": result["value"],
            "unit": result["unit"],
            "raw_median": result["raw_median"],
            "calibration_seconds": result["calibration_seconds"],
            "commit": commit,
        }
    BASELINE.write_text(json.dumps(baseline, indent=2, sort_keys=True) + "\n", encoding="utf-8")


def parse(argv: list[str]) -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("action", choices=("check", "measure", "update"))
    parser.add_argument("metrics", nargs="+", choices=sorted(MARGINS))
    for option in ("--game", "--sim", "--stand-in", "--content", "--json"):
        parser.add_argument(option, type=Path)
    parser.add_argument("--species-shape", choices=("folders", "pack"), default="folders")
    parser.add_argument("--samples", type=int, default=5)
    parser.add_argument("--commit", default="", help="the measured commit, kept in baseline.json by update")
    return parser.parse_args(argv)


def main(argv: list[str]) -> int:
    args = parse(argv)
    programs = perf_probes.Programs(args.game, args.sim, args.stand_in, args.content)
    baseline = json.loads(BASELINE.read_text(encoding="utf-8")) if BASELINE.is_file() else {}
    results = {}
    try:
        for metric in args.metrics:
            run = check if args.action == "check" else lambda m, a, p, _: measure(m, a, p)
            results[metric] = run(metric, args, programs, baseline)
            report(metric, results[metric], baseline)
    except perf_probes.ProbeSkipped as skipped:
        print(f"skipped: {skipped}")
        return SKIPPED
    if args.json:
        args.json.write_text(json.dumps(results, indent=2) + "\n", encoding="utf-8")
    if args.action == "update":
        write_baseline(results, baseline, args.commit)
    problems = [result["problem"] for result in results.values() if result.get("problem")]
    for problem in problems:
        print(f"over budget: {problem}", file=sys.stderr)
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
