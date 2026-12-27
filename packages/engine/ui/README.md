# ui

The game's UI whatever draws it (`services` layer, target `dwe::ui`): the `Ui` facade the app holds, its value
types, the contract, the bitmap fonts and glyphs, images, prompts, the minimap and world map data and the draw-list
renderer. The screens are drawn and run by a backend behind `ui::Backend`: the RmlUi + Lua one is `ui_rmlui`. No file
here uses RmlUi, sol2, Lua or the script module (the module lint's ui-backend rule).
Read [the UI architecture](https://docs.project-folder.com/architecture/ui) and [the backend split](https://docs.project-folder.com/architecture/modules#ui-backend).

## Public files

- `BitmapFont.hpp`: the original's bitmap font, its glyph cells and widths
- `ContractText.hpp`: the contract's screens and texts its JSON and Markdown write
- `DpScale.hpp`: the dp ratio of a window size and a UI scale: half steps on a monitor, the whole design on a phone or tablet
- `ImageReference.hpp`: loads and measures the images a reference (UiImageReference.hpp) names
- `SplitLayoutConstants.hpp`: the documents' flags of the DS split the skins and scripts read
- `SplitPlacement.hpp`: where the DS split puts a document
- `TouchScrollConstants.hpp`: the finger drag and fling tuning of scrolled lists
- `Ui.hpp`: the facade, made of the facets below, over a backend, and `createUi`, which builds it
- `UiAddon.hpp`: a UI addon or plugin as its folder describes it
- `UiAddonHost.hpp`: the facet that turns UI addons and plugins on and off
- `UiAnswerDesk.hpp`: the queries, actions and events of a C table backend, by the contract's keys
- `UiBackend.hpp`: what draws and runs the screens: one group of calls per facet
- `UiBackendCalls.hpp`: the base of each group of backend calls
- `UiBackendChoice.hpp`: which backend runs: the linked ones (`DWE_UI_BACKENDS`), a UI pack's `backend:` wish, its
  library when allowed (`DWE_UI_PLUGINS`) and the one-line fallback to the default
- `UiBackendEntry.hpp`: what a backend starts with (its host tables and area) and what makes one
- `UiBackendHost.hpp`: the host side of a backend: dwe's services behind the host tables
- `UiCommand.hpp`: what a menu asks the app to do, and its sound cues
- `UiContractAnswers.hpp`: what answers the queries and actions (`UiDesc::answers`)
- `UiContractCrossing.hpp`: values, screen arguments and event fields as the C calls take them
- `UiContractEntry.hpp`: the UI API's contract: its version, functions, settings and commands
- `UiContractKeys.hpp`: the contract's names and the C header's keys both ways
- `UiContractLookup.hpp`: a screen's arguments, a result's fields and an entry's kind in the contract's table
- `UiContractOutbox.hpp`: the commands, reports and cues a C table backend sent, until the facets take them
- `UiContractScreens.hpp`: the contract's screens by name and index, and the older names of some
- `UiContractState.hpp`: the store, the screens, the crossing and the answers one host keeps
- `UiContractStore.hpp`: the game's side of the contract a C table backend reaches: settings in, commands, reports and cues out
- `UiContractTypes.hpp`: text keys, enums, assets and whole numbers as their kinds and back
- `UiContractValue.hpp`: contract values between dwe's `UiValue` and the C header's `dwe_ui_value`
- `UiDesc.hpp`: what the app gives the UI: packs, texts, renderer, size, clock, cursor, engine code rules and the contract
- `UiDrawList.hpp`: the frame's draws the backend keeps and the host replays (`dwe_ui_draw_list`)
- `UiEvent.hpp`: the window events a backend may take: pointer, wheel, focus loss and resize
- `UiFrame.hpp`: the facet of the frame: events and input in, layout, commands, cues and settings out
- `UiFrameCalls.hpp`: the frame calls a backend answers: window events, ticks, layout, commands, cues and settings
- `UiGlyphArt.hpp`: the button prompts' glyphs, drawn from code
- `UiHost.hpp`: the C++ views over the host tables the backend reaches dwe through
- `UiHostFiles.hpp`: view of the files table: the packs by asset id (borrowed, `HostBytes`), the engine code rules and
  images
- `UiHostGfx.hpp`: view of the gfx table: textures, geometry, image smoothing and the cursor
- `UiHostInput.hpp`: view of the input table: the player's actions, the device in use and the button prompts of its controls
- `UiHostLog.hpp`: view of the log table
- `UiHostServices.hpp`: the host's services and the state the host tables run on
- `UiHostTables.hpp`: the host tables: aliases of the host half of the C header (`dwe_ui_host`)
- `UiHostText.hpp`: view of the text table: the texts by key, the languages and their case rules
- `UiHostTime.hpp`: view of the host's clock
- `UiHostTypes.hpp`: the plain values the backend shares with dwe: errors, messages, YAML, asset ids, images, the cursor
- `UiHudFeed.hpp`: the facet that feeds the minimap, its markers, generated images and the DS halves
- `UiImageReference.hpp`: what an image path names, as plain values the backend may use
- `UiInputFeed.hpp`: the host input over the app's input state
- `UiInspection.hpp`: the facet that answers about elements: focus, texts, classes, rectangles, overflows
- `UiLook.hpp`: the facet of size, scale, skin, fonts and language
- `UiLookCalls.hpp`: the look calls a backend answers, and the skin setting's name
- `UiMinimap.hpp`: the minimap's grid, layout and markers
- `UiMinimapGround.hpp`: the part of a map the minimap shows and the picture of its ground
- `UiNavigation.hpp`: the menu navigation steps every device produces
- `UiPlainName.hpp`: the plain names addon, skin and screen ids use, and how a YAML node is read as one
- `UiPromptGlyph.hpp`: the glyph of a button prompt and its markup
- `UiPrompts.hpp`: the controls of the button prompts and their labels
- `UiRenderer.hpp`: replays the backend's draw list in the UI pass
- `UiRendererGfx.hpp`: the host drawing over the UI renderer, the upscaler's cache and the window's cursor
- `UiRendererImpl.hpp`: the host's geometry, its texture and geometry handles and the draw list it replays
- `UiScreens.hpp`: the facet of documents and screens: load, show, hide, map, menu
- `UiTableBackend.hpp`: `tableBackend`, which runs a backend of the C header (`dwe_ui_backend.h`) behind `createUi`,
  with the documents extension when the backend gives it
- `UiTextFont.hpp`: the original-look text font setting and its fallbacks
- `UiTouchFling.hpp`: a finger dragging a menu list and its fling
- `UiTypes.hpp`: screen areas and the DS split
- `UiValue.hpp`: the values, arguments and events passed between the menus and the app
- `UiWorldMap.hpp`: the island map's picture as plain values, and its painter

## Diagram

```mermaid
graph LR
  App -->|events, input| Ui
  Ui --- UiScreens & UiFrame & UiLook & UiHudFeed & UiInspection & UiAddonHost
  UiScreens & UiFrame & UiLook & UiHudFeed & UiInspection & UiAddonHost -->|calls| Backend[ui::Backend]
  Backend -.implemented by.-> RmlUiBackend[ui_rmlui]
  RmlUiBackend -->|geometry, draws| UiRenderer
  Ui -->|commands, cues| App
```

Build and test only this package: `packages/tooling/dev.sh test --filter ui` (`--filter ...ui` adds everything that
depends on it, the backend included).
