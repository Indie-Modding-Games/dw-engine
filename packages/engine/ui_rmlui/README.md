# ui_rmlui

The RmlUi + Lua backend of the UI (`services` layer, target `dwe::ui_rmlui`): `RmlUiBackend` implements
`ui::Backend` over one `UiCore`, whose parts live in subsystem folders of `src/` (`document/`, `scripting/`,
`contract/`, `fonts/`, `rendering/`, `prompts/`, `markers/`, `text_fit/`, `input/`, `addons/`): RmlUi documents and
styles read by asset id, their sandboxed Lua scripts, the skins, the fonts and the HUD with the minimap.
Read [the UI architecture](https://docs.project-folder.com/architecture/ui) and [the backend split](https://docs.project-folder.com/architecture/modules#ui-backend).

## Public files

- `BackendMessages.hpp`: the backend's log messages
- `DiscBands.hpp`: the round bands and texts round the minimap
- `DiscMesh.hpp`: the round shapes of the minimap as meshes
- `NativeUiContract.hpp`: the engine's own Lua API, which every game's contract starts with
- `RmlUiBackend.hpp`: the backend: its entry for `ui::createUi` (`entry`), its C table's
  (`dwe_ui_backend_entry_rmlui`) and its skins (`of`)
- `RmlUiCalls.hpp`: the groups of backend calls over `UiCore`, one per facet
- `SkinCatalog.hpp`: the skins the packs offer and the look each gives a screen
- `SkinSheets.hpp`: the style files of a skin, each read once
- `UiConstants.hpp`: the attribute a button prompt leaves on its element
- `UiCore.hpp`: the state the backend's calls share
- `UiDocumentNames.hpp`: the HUD's element ids and the text-key, menu-art and own-sounds attributes
- `UiSkin.hpp`: a skin's description (`skin.yaml`)
- `UiSpriteSheetRcss.hpp`: the RCSS sprite sheet of a skin's image

## Diagram

```mermaid
graph LR
  Ui[ui::Ui facets] -->|ui::Backend calls| RmlUiBackend
  RmlUiBackend --> RmlUiCalls --> UiCore
  UiCore --> RmlUi[RmlUi documents]
  UiCore --> Scripting[scripting: sandboxed Lua] --> ScriptVm
  RmlUi --> RenderBridge[rendering] --> UiRenderer[ui::UiRenderer]
```

Build and test only this package: `packages/tooling/dev.sh test --filter ui_rmlui`.

The tests here cover the backend, with the classic UI's documents as samples. The tests of the screens themselves live
in each UI's repository ([dw-ui-classic](https://github.com/Indie-Modding-Games/dw-ui-classic), `tests/`), built against
this module with `-DDWE_SCREEN_TESTS=<folder>` as `dwe_ui_screen_tests`.
