# save

The saved games: the versioned YAML file, each system's sections and their migrations.

## Public files

- `SaveAutosave.hpp`: the save rules of a ruleset: when the game autosaves
- `SaveFile.hpp`: the save file: its layout version, header and sections
- `SaveMigration.hpp`: the steps that bring an older save up to the current version
- `SaveRecovery.hpp`: the recovery points of a playthrough, for a game the system closes in the background
- `SaveSections.hpp`: how each system puts its state in a save and takes it back
- `SaveSettings.hpp`: the player's settings file
- `SaveSlots.hpp`: the slot files, their backups and the autosave slots
- `SaveStorage.hpp`: where saves are written and read
- `SaveTextKeys.hpp`: the localisation keys of what the player sees about saving

## Diagram

```mermaid
graph LR
  Session -->|sections| SaveSections --> SaveFile
  SaveFile -->|older version| SaveMigration
  SaveSlots --> SaveStorage
  SaveFile --> SaveSlots
  SaveAutosave -->|save rules| Ruleset
```

## Package

- Folder: `packages/game/save`; CMake targets: `dwe::save` (`game` layer).
- Depends on: `assets`, `core`, `ruleset`.
- Documentation: [modules/game/save](https://indie-modding-games.github.io/dw-engine/modules/game/save).

Build and test only this package:

```sh
packages/tooling/dev.sh build --filter save
packages/tooling/dev.sh test --filter save       # its tests (ctest label save)
packages/tooling/dev.sh test --filter ...save    # and those of everything that depends on it
```
