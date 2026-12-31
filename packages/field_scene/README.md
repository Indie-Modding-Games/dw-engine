# field_scene

The field as the player sees it: the map, the characters, the camera, the battle and evolution visuals, the weather
and the light, drawn with `render` and `rhi`. `FieldFeature` implements the ports of `packages/features/field`
(`FieldQueries`, `FieldActorsPort`, `FieldWarpsPort`), so the features reach the field without the GPU. With smooth
motion the disc's species are drawn with the clips of `polish`, while every decision keeps reading their own. It sits in
the `apps` layer; the settings that change it from the menus stay in `apps/game`.

## Public files

- `BattleClips.hpp`: the clips a fighter plays in a battle on the field
- `BattleTypes.hpp`: the battle values the field scene shares with its drawers
- `BodyFace.hpp`: where a character's body faces
- `ChibiStyle.hpp`: the chibi proportions of the characters
- `EvolutionEffects.hpp`: the evolution scene's effects
- `EvolutionPrims.hpp`: the primitives the evolution effects draw
- `FieldActor.hpp`: a character on the field and its model
- `FieldEffects.hpp`: the effects drawn over the field
- `FieldFeature.hpp`: the field scene, its update and draw, and the field ports it implements
- `FieldFighters.hpp`: the fighters of a battle on the field
- `FieldParts.hpp`: the parts of the scene the app reaches
- `FieldSceneMessages.hpp`: the log messages of the scene
- `FieldStage.hpp`: the stage the field is built on
- `FighterFigure.hpp`: a fighter's model and pose
- `GraphicsOptions.hpp`: the graphics options the scene draws with
- `MapChangeView.hpp`: the fade and the map title of a map change
- `MapShown.hpp`: the map on screen
- `MouseSteering.hpp`: walking the player with the mouse
- `PartnerClipFallbacks.hpp`: the clip a partner plays when its own is missing
- `PlaceCommand.hpp`: the command that places a character
- `ScenePrims.hpp`: the primitives drawn over the scene
- `SpeciesBox.hpp`: the box a species' model fits in
- `SpriteCharacters.hpp`: the 2D characters
- `WeatherParticles.hpp`: the rain and snow particles

## Diagram

```mermaid
graph LR
  App[apps/game] -->|builds| FieldFeature
  FieldFeature -->|runs| Field[packages/game/field]
  FieldFeature -.implements.-> Ports[packages/features/field ports]
  Features[story, screens, co-op] --> Ports
  FieldFeature --> Render[render, rhi]
  FieldFeature -->|clips to draw| Polish[dw-extractor: polish]
```

Build and test only this package: `packages/tooling/dev.sh test --filter field_scene`.
