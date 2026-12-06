# modes

The game modes: each mode's `modes/<id>/mode.yaml` manifest and the catalog of those the packages bring.
Read [modules/game/modes](https://indie-modding-games.github.io/dw-engine/modules/game/modes).

## Public files

- `GameMode.hpp`: a mode's manifest, read from its `mode.yaml`
- `ModeCatalog.hpp`: the modes of the mounted packages, and those left out with the reason

## Diagram

```mermaid
graph LR
  Packs[mounted packs: modes/id/mode.yaml] --> GameMode
  GameMode --> ModeCatalog --> Menu[the new game menu]
```

Build and test only this package:

```sh
packages/tooling/dev.sh build --filter modes
packages/tooling/dev.sh test --filter modes       # its tests (ctest label modes)
packages/tooling/dev.sh test --filter ...modes    # and those of everything that depends on it
```
