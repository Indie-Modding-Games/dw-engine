# input_keyboard_mouse

The keyboard and the mouse, one of the device packages of [input](input.md) ([Controls, «Input packages»](../../architecture/controls.md#input-packages)).

`KeyboardMouse` keeps the keys and mouse buttons held, where the pointer is and whether the player moved it this tick. `InputState` hands it the key, mouse button, pointer and wheel events, and losing the focus releases everything it holds. It reads the value of its two binding types, `KeyBinding` and `MouseBinding`, which `input` names as `input::KeyBinding` and `input::MouseBinding`.

## The pointer

A window reports the pointer again when it gains the focus, without the player touching the mouse. Only a report at least 2 pixels away from the last one counts as a move (`movePointer` returns true): that move switches the prompts to the keyboard and mouse and makes `pointerMoved()` true until the tick ends. `notePointer` places the pointer for a move the UI kept for itself, so a click that follows lands where the pointer is, without counting it as the player's move.
