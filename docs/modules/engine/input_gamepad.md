# input_gamepad

Gamepads, one of the device packages of [input](input.md) ([Controls, «Input packages»](../../architecture/controls.md#input-packages)).

## Pad state

`Gamepads` keeps the connected pads (`connected()`, each with its id, family and name), the buttons and axes each one holds, and whether a pad was lost this tick (`lost()`, so the game can pause). Every pad drives the same bindings, `ButtonBinding` and `AxisBinding` (named `input::GamepadButtonBinding` and `input::GamepadAxisBinding` in `input`); the value of a binding is the strongest among the pads. Events of a pad that is not connected are ignored.

An axis binding is one half of an axis: `direction` 1 for the positive half (right, down, a pulled trigger) and -1 for the negative one. The deadzone (`DefaultDeadzone`, 0.2 of each half from the center unless the player sets another) is ignored and the rest is rescaled to 0..1. An action is down from `DownThreshold` (0.5), and a stick half that crosses it is a press of that half (`AxisMove::pressed`), measured the same way. A move out of the deadzone means the player is using that pad (`AxisMove::active`); `use` makes its family the last one, which picks the prompts.

## The family table

`gamepad::FamilyTable` (`dwe/input/gamepad/family_table.hpp`) has one row per `platform::GamepadFamily`, in its order, and is the only place that says what the engine knows about a family; `familyInfo(family)` reads a row (the generic one for an unknown value) and `buttonSymbol(family, button)` what a family prints on a button.

| Column | Use |
|---|---|
| `id` | The family's name in the labels (`prompt.family.<id>.<button>`) and in the scripts (`input.gamepad_family()`) |
| `label` | Its name in the debug UI's input window |
| `faceStyle` | How it marks its face buttons: letters, the four shapes of the original's pad, or only their position |
| `stickClickMark` | How its stick clicks read: `LS`/`RS`, or `L3`/`R3` |
| `usedOnConnect` | In use as soon as it connects: the touch controls are the device of a touch screen before the first finger lands |
| `buttonSymbols` | What it prints on a button: Start and Select's own marks, and the touch controls' confirm (`@accept`, a check) and back (`@back`, an arrow) on the south and east face buttons |

The prompts (`ui/src/prompts.cpp`), the drawn glyphs (`ui/src/glyph_art.cpp`, the symbols of `dwe/input/gamepad/symbols.hpp`), the debug UI and the scripts read the table. A new family is a new `GamepadFamily` value and a new row. `InputState` reads `usedOnConnect` when a pad connects. The USB ids a virtual gamepad of a family borrows (`Platform::attachVirtualGamepad`) stay in `platform`: it attaches the pad and sits below this package, and nothing else uses them.
