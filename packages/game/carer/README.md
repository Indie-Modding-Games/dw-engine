# carer

The poop cleanup and the carer score (option `poop_cleanup`): bag, bins, points, levels, prizes, achievements and the
File City residents' praise.

- Folder: `packages/game/carer`; CMake targets: `dwe::carer` (`game` layer).
- Depends on: `assets`, `core`, `ruleset`.
- Documentation: [modules/game/carer](https://indie-modding-games.github.io/dw-engine/modules/game/carer).

Build and test only this package:

```sh
packages/tooling/dev.sh build --filter carer
packages/tooling/dev.sh test --filter carer
```
