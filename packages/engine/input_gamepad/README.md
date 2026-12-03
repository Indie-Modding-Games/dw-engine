# input_gamepad

Gamepads: the connected pads, what they hold, and the gamepad family table.

- Folder: `packages/engine/input_gamepad`; CMake targets: `dwe::input_gamepad` (`systems` layer).
- Depends on: `core`, `platform`.
- Layout: `CMakeLists.txt` (the package and its dependencies, with `dwe_add_module`), `include/` (the public part, as
  `<dwe/...>`), `src/` and `tests/`.
- Documentation: [modules/engine/input_gamepad](https://indie-modding-games.github.io/dw-engine/modules/engine/input_gamepad).

Build and test only this package:

```sh
packages/tooling/dev.sh build --filter input_gamepad
packages/tooling/dev.sh test --filter input_gamepad       # its tests (ctest label input_gamepad)
packages/tooling/dev.sh test --filter ...input_gamepad    # and those of everything that depends on it
```
