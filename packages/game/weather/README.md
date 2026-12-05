# weather

The field's weather: what the weather is on each map and when it changes.

## Public files

- `WeatherClimate.hpp`: the climate rules and the weather each map has at each hour
- `WeatherLook.hpp`: what the weather looks like on screen, each part from 0 to 1

## Diagram

```mermaid
graph LR
  Session -->|hour, map| WeatherClimate
  WeatherClimate -->|climate yaml| ClimateRulesYaml[ClimateRulesYaml.cpp]
  WeatherClimate --> WeatherLook
  WeatherLook -->|rain, fog, light| Render
```

## Package

- Folder: `packages/game/weather`; CMake targets: `dwe::weather` (`game` layer).
- Depends on: `assets`, `core`.
- Documentation: [modules/game/weather](https://indie-modding-games.github.io/dw-engine/modules/game/weather).

Build and test only this package:

```sh
packages/tooling/dev.sh build --filter weather
packages/tooling/dev.sh test --filter weather       # its tests (ctest label weather)
packages/tooling/dev.sh test --filter ...weather    # and those of everything that depends on it
```
