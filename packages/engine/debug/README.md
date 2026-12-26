# debug

The development overlay, drawn with Dear ImGui: the log with a Lua command line, the frame statistics, the input
devices, the asset viewer and the tuning panel that edits the ruleset live. Never part of the game's own UI. Target
`dwe::debug` (`services` layer); depends on `assets`, `core`, `input`, `platform`, `rhi`, `ruleset` and `script`. Read
[modules/engine/debug](https://docs.project-folder.com/modules/engine/debug).

## Public files

- `DebugImGuiVulkan.hpp`: the setup of ImGui's Vulkan backend, shared with the game's first-run window (only for targets that link ImGui)
- `DebugMessages.hpp`: the tuning panel's messages, as format templates
- `DebugTuning.hpp`: what the tuning panel works on, and the tabs systems add to it
- `DebugTuningDock.hpp`: `TuningDock`, where the game attaches the tuning panel and adds its tabs
- `DebugUi.hpp`: the overlay itself, toggled with the `debug_console` action
- `OverlayShapes.hpp`: shapes a game draws over its picture with the overlay

## Diagram

```mermaid
graph LR
  Game -->|draw, setShapes| DebugUi
  DebugUi --> Console[console: log + Lua] --> ScriptVm
  DebugUi --> AssetViewer --> MountedAssets
  AssetViewer --> AssetIdList
  AssetViewer --> AssetPreview
  Game -->|attach, addTab| TuningDock --> TuningPanel --> TuningModel --> RulesetStore
```

Build and test only this package: `packages/tooling/dev.sh test --filter debug`.
