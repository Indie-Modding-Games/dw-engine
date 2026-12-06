# shop_job

The canyon shop job, improved version (option `shop_job.mode`).

## Public files

- `ShopJob.hpp`: the shop job: the day's lineup, the customers, haggling and the pay
- `ShopJobMessages.hpp`: the error messages of the shop job

## Diagram

```mermaid
graph LR
  Session -->|start, serve, haggle| ShopJob
  ShopJob --> Lineup[lineup.cpp]
  ShopJob -->|shop_job rules| Ruleset
```

## Package

- Folder: `packages/game/shop_job`; CMake targets: `dwe::shop_job` (`game` layer).
- Depends on: `assets`, `core`, `ruleset`.
- Documentation: [modules/game/shop_job](https://indie-modding-games.github.io/dw-engine/modules/game/shop_job).

Build and test only this package:

```sh
packages/tooling/dev.sh build --filter shop_job
packages/tooling/dev.sh test --filter shop_job       # its tests (ctest label shop_job)
packages/tooling/dev.sh test --filter ...shop_job    # and those of everything that depends on it
```
