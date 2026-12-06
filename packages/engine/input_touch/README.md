# input_touch

The touch screen as an input device: the touch controls (a virtual gamepad), finger scrolling with a fling, the bug
report's Select + Start gesture and the DS format's layout of a foldable. Depends on `core`, `platform`, `input`
(`systems` layer, target `dwe::input_touch`). Documentation:
[modules/engine/input_touch](https://indie-modding-games.github.io/dw-engine/modules/engine/input_touch).

## Public files

- `DragStep.hpp`: what a finger's move did to a drag
- `DsLayout.hpp`: the two-screen format's halves, in pixels
- `FingerEvent.hpp`: a finger down, moved, up or cancelled
- `FlingScroller.hpp`: `FlingScroller`, finger scrolling that coasts after a fling
- `FlingTuning.hpp`: the speeds and times of a fling
- `ReportChord.hpp`: `ReportChord`, Select and Start held together ask for a bug report
- `TouchAction.hpp`: the contextual action the bubble shows
- `TouchControls.hpp`: `TouchControls`, the screen as a gamepad of its own
- `TouchDsFormat.hpp`: when a folding phone shows the two-screen format
- `TouchFanCommands.hpp`: the commands of the hub's fan
- `TouchMenuActionButtons.hpp`: `menuActionButtons`, the pad buttons a menu asks the touch row for
- `TouchPad.hpp`: the touch pad's id and name, and `touchPadConnected`
- `TouchScene.hpp`: `TouchScene`, `TouchPanel` and `TouchSizing`: what the game shows and the settings

## Diagram

```mermaid
graph LR
  TouchHud -->|fingers, scene| TouchControls
  TouchControls --> TouchLayout
  TouchControls --> TouchPresses --> HubFan
  TouchControls --> VirtualStick
  TouchControls -->|pad events| InputState
  Menus --> FlingScroller
```

## Build

```sh
packages/tooling/dev.sh build --filter input_touch
packages/tooling/dev.sh test --filter input_touch       # its tests (ctest label input_touch)
packages/tooling/dev.sh test --filter ...input_touch    # and those of everything that depends on it
```
