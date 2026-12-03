# Module rules

How the code is split into modules, what each one may use and the checks that keep it so. The rules live in the build
and in the lint, not in comments: whoever breaks one gets a message that says what to do instead and links the section
below. The [dependency rules](dependency-rules.md) explain why the layers exist.

## Layers

Every module is declared with `dwe_add_module` (or `dwe_add_app`) and a `LAYER`. A module uses its own layer and the
ones below it, never one above. From the bottom up:

| Layer | Folder | What it is | It may not use |
|---|---|---|---|
| `core` | `packages/engine/core` | Types, logging, results, math | |
| `base` | `packages/engine/{platform,rhi,net}`, `packages/formats` | The window and devices, the GPU, the network, the original game's formats | |
| `systems` | `packages/engine/*` | Assets, render, audio, input, scene, animation… | |
| `services` | `packages/engine/*` | Script, UI, ruleset, debug and the module framework (`packages/engine/modules`) | |
| `game` | `packages/game/<system>` | The pure domain: the rules of each game system | `rhi`, `platform`, `modules` |
| `session` | `packages/session` | The game session that joins the game systems | `rhi`, `platform`, `render` |
| `presentation` | `packages/screens` | The screens' view models | `rhi`, `platform`, `render` |
| `features` | `packages/features/<feature>` | The application layer of each feature: its module, services, controllers, presenters and gateways, on top of its domain in `packages/game/<feature>` | `rhi`, `platform` |
| `apps` | `apps/*`, `packages/content` | The programs; `apps/game` is a thin composition root that builds the features and runs them | |

What to do instead when a rule stops you:

- A game module that needs the window, the GPU or a device declares a port (an interface in its `include/`) and the
  layer above fills it.
- `session` and `presentation` run without a window (`dwe-sim`, the tests): they take ports the app fills, or build
  view models the app draws.
- The pure domain knows nothing about the module framework: the feature in `packages/features/<feature>` registers it.
- A feature reaches the window and the devices through ports the app fills.

Other rules: `packages/engine/` only uses the engine; `packages/game/` modules are all in the `game` layer and
`packages/features/` ones in the `features` layer; no package uses `apps/`; only `dwx` uses `formats`. The module
framework in `packages/engine/modules` is generic: it knows nothing about the game, which the engine rule already
enforces.

A feature's package is named `<feature>_feature` (`packages/features/battle` is `battle_feature` in
`packages/tooling/dev.sh --filter` and in the ctest labels), so it differs from its game module; name its module the same way.

## Exports

A module's exports are the headers under its `include/` folder (`include/dwe/<module>/` or
`include/dwe/game/<system>/`). Another module only includes those, and lists the module in its `DEPS`:

```
error: packages/game/battle/src/battle_controller.cpp:3 includes packages/game/field/src/field_scene.hpp
  A module only uses what another exports in its include/ folder. Ask field for what you need through a header in
  its include/dwe/, and list field in the DEPS of battle. See apps/docs/architecture/modules.md#exports
```

- Never include another module's `src/` or `tests/` from production code.
- Tests may share another module's test fixtures (`packages/game/<system>/tests/fixture.hpp`), never its `src/`.
- Game modules do not use each other at all, not even their exports: declare the interface you need in your module
  and let `session` (later, the feature) join the two.
- Features use each other only through the ports a feature exports in its `include/`; export small ports
  (`FieldQueries`, `BattleStarter`), never the whole class.

## Platform

Only `platform` includes or links SDL. Everything else uses the `platform` module's API (`dwe/platform/...`); what is
missing there is added to it. The files that included SDL before the rule are listed in the lint's baseline and leave
it as they move.

## Folders

`packages/` holds the libraries and `apps/` the programs. A module is a folder with a `CMakeLists.txt`, its exports
in `include/`, its code in `src/` and its tests in `tests/`. A folder holds at most 40 C++ files ([limits](#limits)):
when it grows past that, split it by responsibility.

## Names

C++ files are named in PascalCase after their main type: `BattleController.hpp` and `BattleController.cpp`, its tests
`BattleControllerTests.cpp`. One responsibility per file: types and interfaces, constants, one class, and free
functions each go in their own file. Folders stay lowercase. Rust, Lua, YAML and scripts keep their language's
conventions.

The lint fails on a C++ file of `packages/engine/modules` or `packages/features` that is not in PascalCase. Elsewhere it
only prints how many are left, as a warning: the existing files get their names when their module moves.

## Duplication

Reuse code instead of copying it: shared logic goes into a function, a table or a package used everywhere it is
needed. `packages/tooling/ci/clone_check.py` finds token-level clones (50 tokens or more, comments and spaces aside) in the C++,
Lua, Rust and TypeScript sources. A clone that touches a line the change adds is an error; the clones that were there
before print their count as a warning (`--top N` lists the biggest).

## The lint

`packages/tooling/dev.sh lint` runs `packages/tooling/ci/module_lint.py` on the C++ sources it lints, and with `--since <commit>` also
the duplicate check; the CI runs both on the files a pull request changes. `packages/tooling/ci/module_lint_baseline.txt` lists
the violations that were there before a rule. It only shrinks: when a listed violation is gone, the lint fails until
its line is removed. The lint's own tests (`packages/tooling/ci/tests/test_module_lint.py`) include a cross-include that must
fail with its message.

CMake checks the same layers when configuring (`packages/tooling/cmake/DweModule.cmake`), so a forbidden dependency fails
before anything compiles.

## Limits

`packages/tooling/ci/arch_limits.py` prints these metrics on every pull request. They start as warnings and become errors
(`--strict`) once the code meets them.

| Metric | Warning above | Error above |
|---|---|---|
| Lines of the longest function | 80 | 150 |
| Lines of the longest file outside the tests | 800 | 800 |
| Members of a class | 25 | 25 |
| Local includes of a header | 15 | 15 |
| C++ files in a folder | 40 | 40 |
| Includes of another module's private files | 0 | 0 |
| Tests that pass without checking anything | 0 | 0 |

## Tests that need the user's assets

A test that needs the user's disc or extracted content (`DWE_DISC`, `DWE_CONTENT`, `DWE_DECOMP`) gets the path from
`dwe/test_support/user_assets.hpp`. Without it, the test case is marked skipped (`dwe::test_support::skipCase`) and
returns; a case that checks nothing after being marked counts as skipped, and a run whose every case skipped exits with
77, which ctest shows as skipped (`SKIP_RETURN_CODE`). Name such a case "the user's disc…" so it gets a ctest entry of
its own. A test that returns early without marking itself is what the limit "tests that pass without checking
anything" counts.

## Feature map

`apps/docs/features.yaml` lists each feature the player reaches, the module that owns it, how to reach it and the tests that
prove it. A pull request that adds or changes a feature updates its entry and shows the evidence it names.

```yaml
- id: coop.rejoin
  module: coop
  reach: "Play online → Join; cut the guest's network and join again"
  proof:
    unit: [packages/game/coop/tests/rejoin_tests.cpp]
    e2e: [packages/testing/autotest/coop-rejoin.yaml]
  evidence: "the guest back in their seat"
```

`packages/tooling/ci/feature_map.py` checks that each entry has every field, a module that exists and proof files that exist; a
feature without proof is a gap it counts as a warning.
