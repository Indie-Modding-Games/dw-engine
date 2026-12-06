# sim

`dwe-sim`: plays scenarios of the game's systems many times, with no graphics and with seeds, and writes a report.

## Public files

- `SimHeadlessSession.hpp`: headless games (a session and its systems) prepared once per scenario.
- `SimMessages.hpp`: the tool's messages.
- `SimOptions.hpp`: the command line and its `--set` overrides.
- `SimReport.hpp`: the report's statistics, as Markdown and CSV.
- `SimRunner.hpp`: runs a scenario many times, from a seed, on several threads.
- `SimScenario.hpp`: what a scenario is, the metrics it measures and the built-in scenarios.
- `Simulation.hpp`: the whole simulation the options ask for, from the packs to the report.

## Diagram

```mermaid
graph LR
  cli[main.cpp: sim_cli] --> options[SimOptions]
  options --> simulation[Simulation]
  simulation --> runner[SimRunner]
  runner --> scenario[SimScenario: scenarios/]
  scenario --> headless[SimHeadlessSession]
  headless --> session[session]
  runner --> report[SimReport]
```

- Folder: `apps/sim`; CMake targets: `dwe::sim`, the `sim_cli` program (`apps` layer).
- Depends on: `${game_modules}`, `assets`, `content`, `core`, `ruleset`, `session`.
- Layout: `CMakeLists.txt` (the program and its dependencies), `src/`, `scenarios/` and `tests/`.
- Documentation: [modules/apps/sim](https://indie-modding-games.github.io/dw-engine/modules/apps/sim).

Build and test only this package:

```sh
packages/tooling/dev.sh build --filter sim
packages/tooling/dev.sh test --filter sim       # its tests (ctest label sim)
```
