# perf

The performance budget (D12): how long the game takes to reach its main menu, how long the simulator takes per
battle frame, and how much memory the content takes with 1000 synthetic species installed, each compared with
main's number in `baseline.json`. A number over main's plus its margin fails the test and says which. Read
[the performance budget](https://docs.project-folder.com/guides/perf-budget).

## Public files

- `perf_budget.py`: `check`, `measure` and `update` of the metrics against `baseline.json`
- `perf_probes.py`: one sample of each metric, and the calibration that makes times machine independent
- `species_gen.py`: 1000 made-up species as species folders, or as one mods pack for builds before species folders
- `startup.yaml`: the route that starts the game and marks the moment its main menu shows
- `baseline.json`: main's numbers, the unit of each and the commit they were measured on
- `CMakeLists.txt`: the ctest tests `perf.startup`, `perf.sim_frame` and `perf.species_memory` (label `perf`)
- `tests/test_perf_budget.py`: the verdicts, the calibration and the generator, without building anything

## Diagram

```mermaid
graph LR
  Gen[species_gen.py] -->|1000 species| Sim[dwe-sim]
  Route[startup.yaml] --> Game[dwe-game on Xvfb + lavapipe]
  Game & Sim --> Probes[perf_probes.py] -->|median, calibrated| Budget[perf_budget.py]
  Baseline[baseline.json] --> Budget -->|over the margin| Fail[test fails]
```

Run them: `packages/tooling/dev.sh shell -c 'ctest --preset ci -L perf --output-on-failure'`.
