# field_feature

The field as the other features see it: the map shown and how it was entered (`FieldQueries`), the story's hold on
the player's and the partner's clips (`FieldActorsPort`) and the warps to another map (`FieldWarpsPort`), with the
field's clock. The scene behind the ports lives in `packages/field_scene` (`FieldFeature`); other features test against
`src/testing/FakeFieldQueries.hpp`.

## Public files

- `FieldActorsPort.hpp`: the scene clips, the facing and the node points of the player and the partner
- `FieldClock.hpp`: how the field's clock runs behind the menus and in a battle
- `FieldQueries.hpp`: the map shown, its names, how it was entered and the world of its characters
- `FieldWarpsPort.hpp`: an original map by index, the map shown again, a scripted map change

## Diagram

```mermaid
graph LR
  Story[story, screens, co-op] -->|read| FieldQueries
  Story -->|clips, yaw| FieldActorsPort
  Story -->|warp| FieldWarpsPort
  FieldFeature[apps/game FieldFeature] -.implements.-> FieldQueries
  FieldFeature -.implements.-> FieldActorsPort
  FieldFeature -.implements.-> FieldWarpsPort
  Tests[other features' tests] --> FakeFieldQueries -.implements.-> FieldQueries
```

Build and test only this package: `packages/tooling/dev.sh test --filter field_feature`.
