# input

Input by actions: the game asks about actions (`confirm`, `move_left`...), never about keys or buttons. Depends on
`core`, `platform`, `input_keyboard_mouse`, `input_gamepad` (`systems` layer, target `dwe::input`). Documentation:
[modules/engine/input](https://indie-modding-games.github.io/dw-engine/modules/engine/input).

## Public files

- `ActionMap.hpp`: `ActionMap`, which physical controls drive each action, and `defaultActionMap`
- `DeviceKind.hpp`: the kind of device used last: keyboard and mouse, or gamepad
- `InputActionIds.hpp`: the ids of the actions (`confirm`, `move_left`...)
- `InputBinding.hpp`: `Binding`, one physical control that drives an action
- `InputConnectedGamepad.hpp`: a connected gamepad, as the devices list it
- `InputDevices.hpp`: `InputDevices`, the device used last and the connected gamepads
- `InputKeys.hpp`: keyboard keys by position
- `InputState.hpp`: `InputState`, the actions held and pressed this tick, fed with the platform's events
- `InputVector2.hpp`: a 2D vector of the pointer and the sticks

## Diagram

```mermaid
graph LR
  Platform -->|events| InputState
  InputState --> KeyboardMouse
  InputState --> InputDevices --> Gamepads
  InputState --> TickPresses
  ActionMap --> InputState
  Game -->|value, wasPressed| InputState
```

## Build

```sh
packages/tooling/dev.sh build --filter input
packages/tooling/dev.sh test --filter input       # its tests (ctest label input)
packages/tooling/dev.sh test --filter ...input    # and those of everything that depends on it
```
