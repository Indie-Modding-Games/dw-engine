# ui

The game's UI whatever draws it (`services` layer, target `dwe::ui`): the `Ui` facade the app holds, its value
types, the contract, the bitmap fonts and glyphs, images, prompts, the minimap and world map data and the draw-list
renderer. The screens are drawn and run by a backend behind `ui::Backend`: the RmlUi + Lua one is `ui_rmlui`. No file
here uses RmlUi, sol2, Lua or the script module (the module lint's ui-backend rule).
Read [the UI architecture](../../../apps/docs/architecture/ui.md) and [the backend split](../../../apps/docs/architecture/modules.md#ui-backend).

## Public files

- `BitmapFont.hpp`: the original's bitmap font, its glyph cells and widths
- `ContractText.hpp`: the contract's screens and texts its JSON and Markdown write
- `DpScale.hpp`: the dp ratio of a window size and a UI scale
- `ImageReference.hpp`: what an image path names: an asset, a palette and a tone
- `SplitLayoutConstants.hpp`: the documents' flags of the DS split the skins and scripts read
- `SplitPlacement.hpp`: where the DS split puts a document
- `TouchScrollConstants.hpp`: the finger drag and fling tuning of scrolled lists
- `Ui.hpp`: the facade, made of the facets below, over a backend
- `UiAddon.hpp`: a UI addon or plugin as its folder describes it
- `UiAddonHost.hpp`: the facet that turns UI addons and plugins on and off
- `UiBackend.hpp`: what draws and runs the screens: one group of calls per facet
- `UiBackendCalls.hpp`: the base of each group of backend calls
- `UiCommand.hpp`: what a menu asks the app to do, and its sound cues
- `UiContractEntry.hpp`: the UI API's contract: its version, functions, settings and commands
- `UiFrame.hpp`: the facet of the frame: events and input in, layout, commands, cues and settings out
- `UiGlyphArt.hpp`: the button prompts' glyphs, drawn from code
- `UiHudFeed.hpp`: the facet that feeds the minimap, its markers, generated images and the DS halves
- `UiInspection.hpp`: the facet that answers about elements: focus, texts, classes, rectangles, overflows
- `UiLook.hpp`: the facet of size, scale, skin, fonts and language, and the skin setting's name
- `UiMinimap.hpp`: the minimap's grid, layout and markers
- `UiNavigation.hpp`: the menu navigation steps every device produces
- `UiPlainName.hpp`: the plain names addon, skin and screen ids use, and how a YAML node is read as one
- `UiPrompts.hpp`: the controls of the button prompts and their labels
- `UiRenderer.hpp`: draws what the backend recorded, in the UI pass
- `UiRendererImpl.hpp`: the recorded geometry, draws and vertex layout the renderer replays
- `UiScreens.hpp`: the facet of documents and screens: load, show, hide, map, menu
- `UiTextFont.hpp`: the original-look text font setting and its fallbacks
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
