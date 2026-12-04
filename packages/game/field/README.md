# field

The field logic: the player moves around a map, collides, changes screens and talks to NPCs.

- Folder: `packages/game/field`; CMake targets: `dwe::field` (`game` layer).
- Depends on: `assets`, `core`, `scene`.
- Layout: `CMakeLists.txt` (the package and its dependencies, with `dwe_add_module`), `include/` (the public part, as
  `<dwe/...>`), `src/` and `tests/`. `src/field.cpp` holds `Field`'s tick; the rest of `Field` is split by subsystem:
  `src/map/` (map entry and fades, script warps, collision fixes), `src/motion/` (the player, the partner, care walks and
  the other players' moves) and `src/triggers/` (cells and NPCs the player touches).
- Documentation: [modules/game/field](https://indie-modding-games.github.io/dw-engine/modules/game/field).

Build and test only this package:

```sh
packages/tooling/dev.sh build --filter field
packages/tooling/dev.sh test --filter field       # its tests (ctest label field)
packages/tooling/dev.sh test --filter ...field    # and those of everything that depends on it
```
