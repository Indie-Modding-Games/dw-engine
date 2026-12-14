# weather

The field's weather: what the weather is on each map and when it changes.

## Public files

- `WeatherBites.hpp`: the percent a weather adds to or takes from the fish's bite chances
- `WeatherClimate.hpp`: the climate rules and the weather each map has at each hour
- `WeatherEffects.hpp`: what the weather changes in play: the ruleset's weather_effects section
- `WeatherEffectsYaml.hpp`: the readers the weather_effects section's blocks share
- `WeatherExposure.hpp`: what a long spell outdoors under one weather does to the partner: tiredness and a chance of falling sick
- `WeatherHarvest.hpp`: the farm's harvest after a wet or a dry spell of the last hours
- `WeatherKinds.hpp`: the weathers a pack defines as data: their look, veil, falling particles and sound loop
- `WeatherLook.hpp`: what the weather looks like on screen, each part from 0 to 1
- `WeatherMood.hpp`: the weather each species likes and dislikes, and how it sways the partner's happiness
- `WeatherShelters.hpp`: the sheltered rectangles of a map where rain and snow do not fall
- `WeatherSpawns.hpp`: the species a weather brings onto a map instead of its plain wild enemies
- `WeatherYaml.hpp`: the number readers the weather's yaml files share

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
