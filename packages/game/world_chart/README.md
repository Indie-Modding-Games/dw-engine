# world_chart

The world map with no screen: the places, roads, zones and lands of the packs' charts, what the player knows of them,
the camera, the mist, the names that fit, routes and the search. Read
[modules/game/world_chart](../../../apps/docs/modules/game/world_chart.md).

## Public files

- `WorldChart.hpp`: the chart: zones, places, typed roads, lands, pictures and where each map lies
- `WorldChartFile.hpp`: reads `world_map/chart` of each pack, checks it and joins the ones that play now
- `WorldChartView.hpp`: how the chart fits a screen, its three levels and where it is seen from
- `WorldChartCamera.hpp`: what moves the view: zoom at a point, drag with inertia, pinch and flights
- `WorldChartBrowser.hpp`: what a click, a key or a button does to the view and to what is chosen
- `WorldChartPlan.hpp`: the player's goal and the way there
- `WorldChartRoads.hpp`: what the player knows and the shortest way over it
- `WorldChartFill.hpp`: the triangles that fill an outline
- `WorldChartFilters.hpp`: the points with what the player looks for
- `WorldChartFog.hpp`: the mist over the zones nobody has been to, as a mask
- `WorldChartLabels.hpp`: the names that fit, none over another or over a point
- `WorldChartPoints.hpp`: the points of each level, the one under the pointer and the next one in a direction
- `WorldChartSearch.hpp`: places by part of a name, without minding capitals or accents
- `WorldChartTiles.hpp`: the detailed tiles of a picture on screen

## Diagram

```mermaid
graph LR
  Packs[packs' world_map/chart] -->|loadChartLayers| Layers[ChartLayer]
  Layers -->|activeChart| Chart[WorldChart]
  Chart --> Roads[RoadNetwork]
  Visits[visited maps] --> Roads
  Roads --> Known
  Camera --> View
  Chart --> Drawn[names, mist, points, tiles]
  Known --> Drawn
  View --> Drawn
  Drawn --> Screen[world map screen]
```

## Package

- Folder: `packages/game/world_chart`; CMake targets: `dwe::world_chart` (`game` layer).
- Depends on: `assets`, `core`.
- Documentation: [modules/game/world_chart](https://indie-modding-games.github.io/dw-engine/modules/game/world_chart).

Build and test only this package:

```sh
packages/tooling/dev.sh build --filter world_chart
packages/tooling/dev.sh test --filter world_chart       # its tests (ctest label world_chart)
packages/tooling/dev.sh test --filter ...world_chart    # and those of everything that depends on it
```
