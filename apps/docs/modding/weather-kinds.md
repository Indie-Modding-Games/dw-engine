# Weather

The field's weather is an engine improvement and only a look: it never changes a rule. A pack can add two things to
it as data: custom weathers and the shelters where rain and snow stop. Both follow the usual pack layers
([packs and ids](packs.md)): a higher pack's file replaces a lower one's. The base weather itself is described in
[weather](../modules/game/weather.md).

## Custom weathers

`field/weather_kinds.yaml` (schema `field_weather_kinds.schema.json`) lists weathers made of data: a look built from the
base weathers' fields, an optional flat veil, falling particles and a sound loop.

```yaml
kinds:
  - id: digital_storm
    dresses: storm              # shows in place of the storm...
    maps: [gcan*]               # ...on these maps (ids, or prefixes ending in *)
    look: { cloud_cover: 0.9, storm: 1, wind: 0.4 }
    veil: { colour: [0.1, 0.9, 0.5], alpha: 0.12, blend: additive }
    particles: { shape: streak, colour: [0.4, 1, 0.7], alpha: 0.8, per_screen: 60, size: 2, fall: 140, drift: 20 }
    sound: sound/weather/digital_storm
  - id: ash
    look: { cloud_cover: 0.6, fog: 0.3 }
    particles: { shape: dot, colour: [0.55, 0.55, 0.55], per_screen: 50, size: 1.5, fall: 12, drift: 6, sway: 5 }
```

- `id`: lowercase letters, digits and `_`, not a base weather's name.
- `look`: the base look's fields at full strength, 0 to 1 (`cloud_cover`, `rain`, `snow`, `sunshine`, `fog`, `storm`,
  `wind`); a missing field is 0. They draw the base weather's effects (clouds, rain, snow, fog, lightning, wind), light
  the models and the ground as the base ones do, and fade in and out with the weather they dress.
- `veil`: a flat colour over the map, blended by `alpha` (the default) or `additive`.
- `particles`: `shape` is `dot`, `streak`, `leaf` or `petal`; `per_screen` how many per the original's screen width
  at full strength, `size` in the original's pixels, `fall` and `drift` in pixels per second down and to the right,
  `sway` the side-to-side swing. They are fainter at night and stop under the shelters.
- `sound`: a sound of the packs that loops while the weather shows, louder as it gets stronger.
- `dresses` and `maps`, given together: where the custom weather takes the base weather's place. The rolls, the
  forecast and the save keep the base weather: a pack can change how a storm looks somewhere, never when it comes.
  Without them the weather shows only where it is forced: `--weather ash` forces it on every map with weather (over a
  cloudy sky when it dresses nothing), for trying it out.

## Shelters

`field/weather_shelters.yaml` (schema `field_weather_shelters.schema.json`) lists rectangles of a map's background, in
background pixels from its top-left corner, where rain, snow and the custom particles stop: the ground under a roof or
an eave. Splashes never land on the background's depth layers (walls, roofs, trees in front), with or without a
shelter. The game pack has them for the city's square and streets.

```yaml
shelters:
  - maps: [twna*]
    rects:
      - { x: 20, y: 300, width: 116, height: 116 }
```
