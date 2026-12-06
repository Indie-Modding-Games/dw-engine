# content

How the apps assemble packages: the content folder, the team's packages, the player's UI addons and the install from
the player's disc. Read [modules/apps/content](https://indie-modding-games.github.io/dw-engine/modules/apps/content).

## Public files

- `GameContent.hpp`: the content stack the game starts on, and the checks a stack with mods must pass
- `ContentTeamPacks.hpp`: where the team's packs are looked for
- `ContentUserData.hpp`: where the game and `dwe-sim` keep the user's own files
- `ContentUserUiAddons.hpp`: the UI addons the player copied into the user data folder
- `ContentDevAssets.hpp`: the option that turns the dev assets on
- `ContentDevDisc.hpp`: the disc image of the dev assets, read through `dwx`
- `DiscInstall.hpp`: the first start's install of the player's disc
- `ContentPickedImage.hpp`: a picked image staged as something `dwx` can open
- `PickedImageProblem.hpp`: why a picked image could not be staged
- `PickedImageFailure.hpp`: that problem with its details
- `ZipArchive.hpp`: the `.zip` files a player drops in

## Diagram

```mermaid
graph LR
  Team[ContentTeamPacks] --> Game[GameContent]
  User[ContentUserData, ContentUserUiAddons] --> Game
  Disc[DiscInstall] -->|dwx| User
  Picked[ContentPickedImage] --> Disc
  Zip[ZipArchive] --> User
```

Build and test only this package:

```sh
packages/tooling/dev.sh build --filter content
packages/tooling/dev.sh test --filter content       # its tests (ctest label content)
packages/tooling/dev.sh test --filter ...content    # and those of everything that depends on it
```
