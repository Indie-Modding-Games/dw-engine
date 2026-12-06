# input_gamepad

Gamepads: the connected pads, what they hold, and the gamepad family table. Depends on `core`, `platform` (`systems`
layer, target `dwe::input_gamepad`). Documentation:
[modules/engine/input_gamepad](https://indie-modding-games.github.io/dw-engine/modules/engine/input_gamepad).

## Public files

- `AxisBinding.hpp`: one half of a gamepad axis bound to an action
- `AxisMove.hpp`: what an axis move did: left the deadzone, pressed a half
- `ButtonBinding.hpp`: a gamepad button bound to an action
- `ButtonSymbol.hpp`: what a family prints on one of its buttons
- `ConnectedGamepad.hpp`: a connected pad: its id, family and name
- `FaceStyle.hpp`: how a family marks its four face buttons
- `FamilyInfo.hpp`: everything the engine knows about a family of gamepads
- `GamepadFamilies.hpp`: `familyInfo`, the row of a family
- `GamepadFamilyTable.hpp`: the family table, one row per family
- `Gamepads.hpp`: `Gamepads`, the connected pads and what each one holds
- `GamepadSymbols.hpp`: the named button symbols (`@accept`...)
- `GamepadThresholds.hpp`: the deadzone and the down threshold
- `PadState.hpp`: the buttons and axes one pad holds

## Diagram

```mermaid
graph LR
  InputState --> Gamepads --> PadState
  Gamepads --> GamepadFamilies --> GamepadFamilyTable
  Prompts -->|familyInfo| GamepadFamilies
```

## Build

```sh
packages/tooling/dev.sh build --filter input_gamepad
packages/tooling/dev.sh test --filter input_gamepad       # its tests (ctest label input_gamepad)
packages/tooling/dev.sh test --filter ...input_gamepad    # and those of everything that depends on it
```
