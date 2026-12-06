# ui

The game's UI (`services` layer, target `dwe::ui`): RmlUi documents and styles read by asset id, their sandboxed Lua
scripts, the skins, the fonts and the HUD with the minimap. `Ui` is the facade the app holds; its facets share one
`UiCore`, whose parts live in subsystem folders of `src/` (`document/`, `scripting/`, `contract/`, `fonts/`,
`glyphs/`, `images/`, `rendering/`, `prompts/`, `minimap/`, `markers/`, `text_fit/`, `input/`, `addons/`).
Read [the UI architecture](../../../apps/docs/architecture/ui.md).

## Public files

- `BitmapFont.hpp`: the original's bitmap font, its glyph cells and widths
- `ImageReference.hpp`: what an image path names: an asset, a palette and a tone
- `SkinCatalog.hpp`: the skins the packs offer and the look each gives a screen
- `Ui.hpp`: the facade, made of the facets below
- `UiAddon.hpp`: a UI addon or plugin as its folder describes it
- `UiAddonHost.hpp`: the facet that turns UI addons and plugins on and off
- `UiCommand.hpp`: what a menu asks the app to do, and its sound cues
- `UiConstants.hpp`: the attribute a button prompt leaves on its element
- `UiContractEntry.hpp`: the UI API's contract: its version, functions, settings and commands
- `UiCore.hpp`: the state the facets share
- `UiDesc.hpp`: what the UI is created with, and the cursor a skin asks for
- `UiDocumentNames.hpp`: the HUD's element ids and the text-key, menu-art and own-sounds attributes
- `UiFrame.hpp`: the facet of the frame: events and input in, layout, commands, cues and settings out
- `UiGlyphArt.hpp`: the button prompts' glyphs, drawn from code
- `UiHudFeed.hpp`: the facet that feeds the minimap, its markers, generated images and the DS halves
- `UiInspection.hpp`: the facet that answers about elements: focus, texts, classes, rectangles, overflows
- `UiLook.hpp`: the facet of size, scale, skin, fonts and language
- `UiMinimap.hpp`: the minimap's grid, layout and markers
- `UiNavigation.hpp`: the menu navigation steps every device produces
- `UiPlainName.hpp`: the plain names addon, skin and screen ids use, and how a YAML node is read as one
- `UiPrompts.hpp`: the controls of the button prompts and their labels
- `UiRenderer.hpp`: draws what the UI recorded, in the UI pass
- `UiScreens.hpp`: the facet of documents and screens: load, show, hide, map, menu
- `UiSkin.hpp`: a skin's description (`skin.yaml`) and the skin setting
- `UiSpriteSheetRcss.hpp`: the RCSS sprite sheet of a skin's image
- `UiTextFont.hpp`: the original-look text font setting and its fallbacks
- `UiTypes.hpp`: screen areas and the DS split
- `UiValue.hpp`: the values, arguments and events passed between the menus and the app
- `UiWorldMap.hpp`: the island map's picture as plain values, and its painter

## Diagram

```mermaid
graph LR
  App -->|events, input| Ui
  Ui --- UiScreens & UiFrame & UiLook & UiHudFeed & UiInspection & UiAddonHost
  UiScreens & UiFrame & UiLook & UiHudFeed & UiInspection & UiAddonHost --> UiCore
  UiCore --> RmlUi[RmlUi documents]
  UiCore --> Scripting[scripting: sandboxed Lua] --> ScriptVm
  RmlUi --> RenderBridge[rendering] --> UiRenderer
  Ui -->|commands, cues| App
```

Build and test only this package: `packages/tooling/dev.sh test --filter ui` (`--filter ...ui` adds everything that
depends on it).
