# carer

The poop cleanup and the carer score (option `poop_cleanup`): bag, bins, points, levels, prizes,
achievements and the File City residents' praise.

## Public files

- `Carer.hpp`: the carer: the bag, the score, its levels and prizes, and the residents' praise
- `CarerBins.hpp`: the trash bins of the maps, read from their YAML
- `CarerMessages.hpp`: the error message parts of the carer's rules

## Diagram

```mermaid
graph LR
  Session -->|pick up, empty, praise| Carer
  Carer -->|poop_care rules| Ruleset
  Carer --> CarerBins -->|bins yaml| Assets
```

## Package

- Folder: `packages/game/carer`; CMake targets: `dwe::carer` (`game` layer).
- Depends on: `assets`, `core`, `ruleset`.
- Documentation: [modules/game/carer](https://indie-modding-games.github.io/dw-engine/modules/game/carer).

Build and test only this package:

```sh
packages/tooling/dev.sh build --filter carer
packages/tooling/dev.sh test --filter carer
```
