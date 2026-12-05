# core_feature

What the game's features share that is not a game system. For now the player's own images: the pack the launcher
fills in the user's data folder, whether it is on and the pack the game mounts (apps/docs/guides/custom-images.md).

## Public files

- `CustomImages.hpp`: the pack's folder, its image count, its switch and the pack to mount
- `CustomImagesConstants.hpp`: the folder, file and key names the launcher shares

## Diagram

```mermaid
graph LR
  Launcher[launcher] -->|writes| Folder[data/custom-images]
  App[apps/game launcher hand-off] --> CustomImages
  CustomImages -->|reads| Folder
```

Build and test only this package: `packages/tooling/dev.sh test --filter core_feature`.
