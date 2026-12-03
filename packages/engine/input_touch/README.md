# input_touch

The touch screen as an input device: the touch controls (a virtual gamepad), finger scrolling with a fling, the bug
report's Select + Start gesture and the DS format's layout of a foldable.

- Folder: `packages/engine/input_touch`; CMake targets: `dwe::input_touch` (`systems` layer).
- Depends on: `core`, `platform`, `input`.
- Layout: `CMakeLists.txt` (the package and its dependencies, with `dwe_add_module`), `include/` (the public part, as
  `<dwe/input/touch/...>`, one folder per feature: `controls`, `scroll`, `report_chord`, `ds`), `src/` and `tests/`
  (the same folders).
- Documentation: [modules/engine/input_touch](https://indie-modding-games.github.io/dw-engine/modules/engine/input_touch).

Build and test only this package:

```sh
packages/tooling/dev.sh build --filter input_touch
packages/tooling/dev.sh test --filter input_touch       # its tests (ctest label input_touch)
packages/tooling/dev.sh test --filter ...input_touch    # and those of everything that depends on it
```
