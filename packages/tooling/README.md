# tooling

The scripts that build, test, check and ship `dwe`: the developer entry `dev.sh`, the local gate, the CI checks, the
code generators, the packaging and release scripts, the art generators and the style tools. Shell and Python with no
package of their own; CMake registers their Python tests. Read
[contributing](https://indie-modding-games.github.io/dw-engine/contributing).

## Public files

- `dev.sh`: the entry for building, testing and running everything (`dev.sh --help`)
- `gate.sh`, `gate/`: the local gate and its incremental clang-tidy scope
- `ci/`: the architecture checks (`arch_limits.py`, `clone_check.py`, `layout_rules.py`, `module_lint.py`...); the skin checks live with the classic UI (dw-ui-classic's `checks/`)
- `codegen/`: the C++ and TypeScript generated from the netplay and UI contracts (the TypeScript is the dw-signal repository's)
- `android.sh`, `android/`, `stage_android_game.sh`: the Android build and the game bundle the launcher's APKs carry
- `package/`, `package_*.sh`, `release_local.sh`: the packages and the release manifest
- `art/`, `make_cursor.py`, `new_skin.py`, `skin_sheet.py`: the generated art, a new UI skin and a screen in every skin side by side
- `style/`: the formatters and linters run on the changed files
- `oracle_compare.py`, `port_coverage.py`: the comparison with the original's traces and the port coverage

## Diagram

```mermaid
graph LR
  Dev[dev.sh] --> CMake[cmake presets, ctest]
  Dev --> Android[android.sh]
  Gate[gate.sh] --> Dev
  Gate --> CI[ci/ checks] & Style[style/]
  Release[release_local.sh] --> Package[package/ manifest]
```
