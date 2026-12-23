# world_chart

The world map with no screen (`dwe::game::world_chart`, `game` layer): what the packs draw on it, what the player knows of it, and everything the screen asks while it moves. It depends on `core` and `assets`. [The game's screen](../apps/game.md#world-map) draws it.

## The chart file

Each pack may carry one `world_map/chart.yaml` (schema `world_chart.schema.json`). A point is `[x, y]` in units of the island picture, which measures 160 x 100, with y growing southwards; a box is `[x, y, width, height]`.

| Section | What it holds |
|---|---|
| `zones` | The areas: `id`, `name` (a slot of `main.map_names`, or a text key), `about`, `main` (the place that stands for it from afar), `at` (where its mark lies) and `outlines`, one polygon per part |
| `places` | The points up close: `id`, `zone`, `at`, `name`, `services`, and `below` or `inside` with the place they hang from |
| `roads` | From one place to another along `path`. `kind`: `walk`, `maze`, `mine`, `tunnel`, `boat`, `bird`, `lift`, `fall`, `inside` |
| `maps` | Where each map lies: `{place, at}`. Several maps may share a place |
| `lands` | What the world level shows: `name`, `about`, `at`, `box` and the `seaway` that leads to it |
| `pictures` | The art: `image`, `box` and, for the detail, `tiles` |

`services` are what the filters look for: `toilet`, `shop`, `save`, `bird`, `arena`, `restaurant`, `cards`, `training`, `boat`, `drinks`, `fishing`, `play`.

A `maze` is drawn but no route crosses it. A `fall` is taken one way. A `bird` leaves only from the stop the player flies from.

`packages/tooling/art/make_world_chart.py` writes the file from the map drawing's own data.

### Pictures and tiles

A picture is a texture of its pack over its `box`. With `tiles: {columns, rows, from_scale}` it also has detailed pieces named `<image>_<column>_<row>`; the screen loads only the ones it shows, and only past `from_scale` pixels per unit. Two more textures are optional: `<image>_sea`, white where the picture is water, which takes the skin's sea colour, and `<image>_clouds`, drawn over it from afar.

The island is the team's own drawing, rendered from a terrain made for this map: nothing in it comes from the disc. Its 28 files take 5.6 MB in KTX2, the largest one 0.6 MB.

## A pack adds to the map

The base chart is joined with the one of each pack that plays now, in the packs' order. What has the same `id` replaces it; roads are the same when their ends and kind are, and a map moves to its last spot. The larger pictures go under the smaller ones, so the sea of a layer lies below the island. A layer that names a place or zone nobody has is left out with a warning, and the rest of the map stays.

A pack that is mounted but not active adds nothing: `activeChart(layers, packActive)` asks that one question for each pack.

This chart hangs a cave of its own under a place of the base map:

```yaml
zones:
  - {id: ember_cave, name: ember_map.cave, about: ember_map.cave_about, main: ember_hall, at: [13, 62]}
places:
  - {id: ember_hall, zone: ember_cave, at: [13, 62], name: ember_map.hall, services: [save], below: betl04}
roads:
  - {from: betl04, to: ember_hall, kind: lift, path: [[11.16, 58.76], [13, 62]]}
maps:
  ember01: {place: ember_hall, at: [13, 62]}
pictures:
  - {image: world_map/ember_ground, box: [6, 55, 14, 12]}
```

A pack that adds a land in `lands` far from the island opens the world level, over the island one.

## What the player knows

`RoadNetwork::known(visited maps, current map)` gives the places and zones of the maps the player has been to, and what is one road away from them. Everything else is mist (`fogOver`: a mask of four texels per unit, clear around what is known, thinner over what is next) and has no name.

`route` is the shortest way over known places, in chart units. `nearestIn` chooses the place of a zone with the shortest way.

## Camera

`Frame` says how the chart fits a screen, `View` where it is seen from, and `Camera` moves it. The home scale fits the island; under 0.66 of it the map is at the world level, over 2 at the zone level. The deepest zoom draws the picture pixel by pixel, no closer. Zooming keeps the point under the cursor still and is reached over the next frames; a drag goes on with 93.5 % of its speed each 60 Hz frame; past an edge the drag is slower and the view comes back.

## Going over the map

`Browser` holds the camera and the `Selection`: what the player points at and what he has chosen. `point` takes the pointer, `step` the arrows or a stick, which go to the closest point that way and bring it into view. `enter` goes into a land or a zone and opens the card of a place up close; `back` closes the card, then goes up a level, and says when there is nothing left to go back from. `goHome` goes to the player and `find` to what a search found.

`Plan` keeps the goal and the way to it. A zone's goal is its closest place, choosing the goal again takes it off, and it ends when the player gets there. `Filters` keeps what he looks for: `passes` says which points stay lit. `searchChart` minds neither capitals nor accents, and `lettersAfter` gives the letters that may come next, for who writes without a keyboard.

## Names

`placeLabels` tries the spots around each point, the areas with more maps first. A name lies only where its own point is the closest one and never on the landmark of another area. Of the free spots it takes the one that hides the least of the roads (`LabelGround`). An area's name may cover a small stop of a road when there is nothing better, never a big point, a mark or another name; if it still does not fit, it waits until the player comes closer. Two points with the same name share one.
