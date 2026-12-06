# input_keyboard_mouse

The keyboard and the mouse: the keys and mouse buttons held and the pointer. Depends on `core`, `platform` (`systems`
layer, target `dwe::input_keyboard_mouse`). Documentation:
[modules/engine/input_keyboard_mouse](https://indie-modding-games.github.io/dw-engine/modules/engine/input_keyboard_mouse).

## Public files

- `KeyBinding.hpp`: a key bound to an action
- `KeyboardMouse.hpp`: `KeyboardMouse`, the keys and mouse buttons held and the pointer
- `MouseBinding.hpp`: a mouse button bound to an action

## Diagram

```mermaid
graph LR
  InputState -->|keys, buttons, pointer| KeyboardMouse
  ActionMap --> KeyBinding
  ActionMap --> MouseBinding
```

## Build

```sh
packages/tooling/dev.sh build --filter input_keyboard_mouse
packages/tooling/dev.sh test --filter input_keyboard_mouse       # its tests (ctest label input_keyboard_mouse)
packages/tooling/dev.sh test --filter ...input_keyboard_mouse    # and those of everything that depends on it
```
