# signs

The signs painted into the map images, written again in the player's language: each pack's sign overlays, the old
text cleared and the new one drawn with a font into the image's own palette. Target `dwe::signs` (`systems` layer);
depends on `assets` and `core`. Read [modules/engine/signs](https://docs.project-folder.com/modules/engine/signs).

## Public files

- `MapSigns.hpp`: the packs' overlays and fonts, and the patches painted per map and language
- `SignFont.hpp`: a TrueType or OpenType font drawn to coverage, with its fallbacks
- `SignOverlay.hpp`: the sign overlay format, its reading and its merge per language
- `SignsSignPainter.hpp`: paints signs into a map's images as palette indices
- `SignWords.hpp`: the words of a renewed map, on a sheet that lies over its picture

## Diagram

```mermaid
graph LR
  Packs[signs/ and ui/fonts/] --> MapSigns
  MapSigns -->|SignOverlay| SignPainter[paintSign]
  SignFont --> SignPainter
  SignPainter -->|patches| MapImages[map images]
```

Build and test only this package: `packages/tooling/dev.sh test --filter signs`.
