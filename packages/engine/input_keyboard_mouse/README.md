# input_keyboard_mouse

The keyboard and the mouse: the keys and mouse buttons held and the pointer.

- Folder: `packages/engine/input_keyboard_mouse`; CMake targets: `dwe::input_keyboard_mouse` (`systems` layer).
- Depends on: `core`, `platform`.
- Layout: `CMakeLists.txt` (the package and its dependencies, with `dwe_add_module`), `include/` (the public part, as
  `<dwe/...>`), `src/` and `tests/`.
- Documentation: [modules/engine/input_keyboard_mouse](https://indie-modding-games.github.io/dw-engine/modules/engine/input_keyboard_mouse).

Build and test only this package:

```sh
packages/tooling/dev.sh build --filter input_keyboard_mouse
packages/tooling/dev.sh test --filter input_keyboard_mouse       # its tests (ctest label input_keyboard_mouse)
packages/tooling/dev.sh test --filter ...input_keyboard_mouse    # and those of everything that depends on it
```
