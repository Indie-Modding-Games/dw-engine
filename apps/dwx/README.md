# dwx

The asset tool: it reads the player's disc image, extracts the `base` package, checks it, cooks it and packs it.

## Public files

- `CookCache.hpp`: what a cook leaves next to its output so the next cook keeps what did not change
- `DuelDrive.hpp`: a drive file of the card game's disc with its file system read
- `DuelExtractors.hpp`: the extractors of the card game's disc into the duel_base pack
- `DuelYaml.hpp`: the duel_base pack's documents built from what formats reads of the card disc
- `GlbCooker.hpp`: checks a binary glTF before it goes into a cooked pack
- `PackStoryModules.hpp`: reads the story script modules out of the mounted packs
- `ReachWalk.hpp`: the walk through a map's collision that the reach audit runs
- `ScriptWarpExtraction.hpp`: the warps a map's script holds, as the extractor writes them
- `SoundBankPlace.hpp`: where a sound bank is in its file and the names of its outputs
- `SoundUsers.hpp`: which maps, partners, enemies and scripts use a bank or a track
- `SpeciesFolders.hpp`: moves the disc's per-species tables into species folders
- `StaticModelScenes.hpp`: the scenes that place static models and the textures they read at run time
- `VabYaml.hpp`: the YAML that describes a sound bank's VAB
- `YamlScalars.hpp`: the YAML scalars the extractors write

## Diagram

```mermaid
graph LR
  Disc -->|extract| Extractors --> BasePack[base pack]
  BasePack -->|validate| Validator
  BasePack -->|cook| Cook --> CookCache
  Cook --> GlbCooker
  Cook -->|pack| Pak[.pak]
  BasePack -->|reach audit| ReachWalk
```

## Package

- Folder: `apps/dwx`; CMake targets: `dwe::dwx`, the `dwx_cli` program (`apps` layer).
- Depends on: `assets`, `core`, `formats`.
- Documentation: [modules/apps/dwx](https://indie-modding-games.github.io/dw-engine/modules/apps/dwx).

Build and test only this package:

```sh
packages/tooling/dev.sh build --filter dwx
packages/tooling/dev.sh test --filter dwx       # its tests (ctest label dwx)
```
