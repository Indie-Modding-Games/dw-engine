# ui

The game's UI: documents and styles read by asset id, their scripts and their skins.

- Folder: `packages/engine/ui`; CMake targets: `dwe::ui` (`services` layer).
- Depends on: `assets`, `core`, `input`, `input_touch`, `platform`, `render`, `script`.
- Layout: `CMakeLists.txt` (the package and its dependencies, with `dwe_add_module`), `include/` (the public part, as
  `<dwe/...>`), `src/` and `tests/`. In `src/`, `ui.cpp` is the `Ui` facade over `UiCore`, whose parts live in
  `document/` (loading, skins, texts, settings, commands, the Lua bridge), `input/` (menu navigation, pointer),
  `markers/` (the minimap and its marks), `fonts/` and `addons/`.
- Documentation: [modules/engine/ui](https://indie-modding-games.github.io/dw-engine/modules/engine/ui).

Build and test only this package:

```sh
packages/tooling/dev.sh build --filter ui
packages/tooling/dev.sh test --filter ui       # its tests (ctest label ui)
packages/tooling/dev.sh test --filter ...ui    # and those of everything that depends on it
```
