# Controls

Which actions the engine offers, what triggers them on each device and how they are used depending on the context. It
is the reference for the action map (`defaultActionMap`) and for the per-document behaviors. The bag in battle is
opened with `menu` (same as in the field) and the keyboard is on the `WASD` cluster; `Esc` opens the options and
`cancel` is on `Ctrl` ([below](#esc-opens-the-options-cancel-is-on-ctrl)).

## Principles

The same physical button should always mean the same thing within a family:

- **`confirm`** — accept / choose / advance. Never opens new menus.
- **`cancel`** — go back / close / undo. Never opens anything.
- **`menu`** — the context's menu. In the field, the full pause menu (bag, partner, options, save,
  quit). In battle, the battle menu: only bag and options, with no save or quit.
- **`pause`** — freezes time. It is available wherever a game is running.
- **`walk`** — held modifier. It must not share a button with any pressed action.
- **`alt` / `extra`** — secondary actions tied to the original controller (○ and □). They are only used where the
  context reads them. On the gamepad `alt` shares north with `menu` (in fishing and the card shop it is read held
  —`isDown`— and there `menu` opens nothing); it is a deliberate exception. On the keyboard they are in the `WASD`
  cluster, away from `Home`/`Delete`.

In addition, two practical rules for the keyboard:

- **Modern keys, playable with one or two hands.** Frequent actions go in the `WASD` cluster and its
  neighbors (`Q` `E` `R` `F` `C` `V` `X` `Z`, `Tab`, `Space`, `Shift`, `Ctrl`), not on function rows or on document
  navigation keys (`Home`, `End`, `Delete`, `PageUp`).
- **Careful with keys that type text.** The action map uses single keys, with no modifiers. The name box
  (`flow/options/NamingBox.cpp`) processes the text **before** the actions (`NamingBox::press`: *"its keys are also the
  movement and confirm actions"*), so a letter assigned to an action **will be typed** when naming and
  will not trigger the action on that screen. That is why `E`/`Q` do not
  trigger `alt`/`extra` in that box (see the note under the map).

On-screen prompts are generated from the action (`ui::promptControl`), not from the button, so reassigning
does not break the player's hints. The device used last decides which glyph is shown. A
modifier assigned on both sides (cancel with both Ctrl keys, walk with both Shift keys) is named as the pair:
the prompt says "Ctrl", not "Left Ctrl", which also fits in the narrow prompt rows (the evolution tree's).

## Current action map

Single source: `packages/engine/input/src/default_action_map.cpp:defaultActionMap`. The first binding of an action is the
one the prompts show.

| Action | Keyboard | Mouse | Gamepad | Use |
|---|---|---|---|---|
| `confirm` | Space, Enter, **F** | Left click | South | Choose a command (battle), accept, advance text boxes, click of the focused element. `F` is the "use/interact" alias next to `WASD`; `Space` is the one the prompts show. |
| `cancel` | Left/Right Ctrl, Backspace | Right click | East | Go back / close. `Esc` was freed for `settings` (the classic PC pause menu); the prompts show Ctrl. |
| `menu` | Tab | — | North | Pause menu in the field; **in battle it opens the bag**. |
| `pause` | P | — | Start | Freezes time; the pause box also opens from battle. The "Pause" media key was removed. |
| `settings` | Esc, F10 | — | Back | In-game options: they open the pause menu directly on its options page, and close it if it was already there. During Start's pause they end it, also where the options are shut (a battle). The prompt under the pause box names the device's keys. |
| `world_map` | M | — | LeftShoulder | Island map. A dwe improvement; unused in the original. |
| `care` | C | — | D-pad up | Care menu on the field ([quality of life](../guides/quality-of-life.md#care-menu)). A dwe improvement. |
| `scoop` | **X** | — | D-pad down | Scoops the poop pile in reach with the poop kit, without opening the care menu ([poop care](../reference/poop-care.md)). Only with the poop cleanup option on and the kit in the bag. A dwe improvement. |
| `sprint` | Left Alt | — | Right trigger | Held while running: about 40% faster ([quality of life](../guides/quality-of-life.md#sprint)). A dwe improvement. |
| `move_left/right/up/down` | A/D/W/S or arrows | — | Left stick | The field's movement, and the menus' directions too (`nav_*`). The pad's D-pad does not walk. |
| `nav_up/down/left/right` | Arrows, and the keys of `move_*` (W/A/S/D) | — | Left stick, D-pad | The menus' directions on every screen. The movement keys follow the player's own binding of `move_*`. Three places keep them for something else: a Folder battle (the stances), the card duel's table (D is the charge) and a text field, where they are letters; the arrows and the stick work there too. The prompts name the arrows. |
| `cross_up/down/left/right` | — | — | D-pad | The pad's cross as the menus' directions, everywhere but in a Folder battle, where it picks the stances; a Classic one has none, so there it moves the cursor (`stancesTakeDirections`). |
| `battle_stance_aggressive/hold/distance/defend` | W/A/S/D | — | D-pad ↑/←/→/↓ | A Folder battle's stances, in the cross's directions (Aggressive above, Hold to the left, Distance to the right, Guard below). They order the strip's command directly; while a menu is open they do nothing. |
| `battle_slot_1/2/3/4` | 1 / 2 / 3 / 4 | — | — | A Folder battle's techniques' slots, in the equipped order (the slot's button names its number). They share keys with `debug_time_*`, whose views are elsewhere. |
| `battle_target` | G | — | RightShoulder (R1) | A Folder battle's next foe (the strip's Change). G has no other binding; R1's `walk` is the field's alone. |
| `card_charge` / `card_redraw` / `card_look` / `card_menu` | D / C / V / Esc | — | L1 / R1 / West / Back | The [card duel](../modules/game/card_duel.md#the-duel-screen) only: a card as points, a new hand, a closer look, and close or the duel's menu. They share keys with the field and the battle, which are elsewhere. |
| `deck_remove` / `deck_side` / `deck_filters` / `deck_complete` | Del / Tab / V / A | — | West / North / L2 / R3 | The [deck builder](../modules/game/card_duel.md#the-deck-builder) only: a copy out of the deck, from the cards to the deck and back, the filters, and the free places filled. They share keys with the field, which stands still meanwhile; A is no direction there. |
| `deck_rename` / `deck_menu` / `deck_page_previous` / `deck_page_next` | R / M / PgUp, wheel / PgDn, wheel | — | — / R2 / Right stick up / Right stick down | The deck builder only: the deck's name, its menu (use, complete, name, copy, new, delete) and the pages of the cards. `tab_previous`/`tab_next` go through the decks. |
| `map_zoom_in` / `map_zoom_out` | + / − (also on the number pad), PgUp / PgDn, mouse wheel | — | R2 / L2 | The [world map](../modules/apps/game.md#world-map) only: closer or farther. The + and − keys are the ones of the US, Spanish and German keyboards. |
| `map_home` / `map_goal` / `map_filters` / `map_search` / `map_legend` / `map_friend` / `map_back` | H / G / V / B / L / Tab / Esc | — | L3 / North / West / R3 / Back / R1 / — | The world map only: back to the player, set or clear the goal, filters, search, legend, the next friend, and one step back, which on Android is also the system's back button. They share keys with the field, which stands still meanwhile. |
| `map_pan_left/right/up/down` | drag with the mouse | — | Right stick | The world map only: moves it. The arrows, D-pad and left stick step from place to place (`nav_*`). |
| `walk` | Left/Right Shift | — | **RightShoulder (R1)** | Hold to walk instead of run. It no longer shares west with `extra`. |
| `alt` | **E** | — | **North (△)** | The original's ○ button. Lowers the camera while fishing, buy 10 in the card shop, cursor to "Back" in the name box (gamepad). Shares north with `menu`. |
| `extra` | **Q** | — | West (□) | The original's □ button. Triggers the finisher in battle; clears everything in the name box (gamepad); advances phases in shops. |
| `tab_previous` / `tab_next` | **Q** / **E** | — | LeftShoulder (L1) / RightShoulder (R1) | Previous / next tab of a page with tabs (the [in-game options](../modules/apps/game.md#in-game-options)); they arrive as `NavCommand::TabPrevious`/`TabNext` and a page without tabs does not use them. They share a key with `extra`/`alt` and a button with `world_map`/`walk`, which do nothing while the menu is open. |
| `help` | H | — | Left trigger | On-screen rules of the minigame (the shop job: opens and closes its panel while its bar is visible). A dwe improvement; F1 belongs to the console. |
| `trade` | T | — | RightStick (R3) | Co-op only: asks the nearest player in reach for an item trade ([multiplayer, §6.2](multiplayer.md)). The hint under that player's tag names the key. |
| `debug_console` | ` or F1 | — | — | Development console. |
| `dev_menu` | Ctrl+Shift+F9 | — | — | The hidden developer menu, only with the three keys together (`dev_menu_ctrl`, `dev_menu_shift`, `developerMenuAsked`); no player menu names it. On Android the DS settings panel has a debug entry that makes the same toggle (`open_dev_menu`): a phone has no keyboard. It holds the developer switches (developer tools, exploration shortcuts) and, in a game, the console's actions. Ctrl+Shift+F10 was asked for, but F10 is `settings` and would open the options too. |
| `report_bug` | F12 | Select + Start held for one second | Select + Start (the two pills at the top) held for one second | In-game bug report. On a gamepad and the touch controls the gesture is `ReportChord` ([input_touch](../modules/engine/input_touch.md#the-bug-report-gesture)): each of Select (options) and Start (pause) opens a menu by itself, so a press of either waits 0.15 s before it is passed on; if the other joins in that time neither is passed on, and when both have been held for 1 s the game asks for the report (the same `report_bug` path as F12, with its toast). Letting go earlier, or of one of them, asks for nothing and opens no menu. Only in a game, and only while the last device used is a gamepad (the touch controls count); with a keyboard F12 is the way. |
| `screenshot` | F8, Print Screen | — | — | Saves a screenshot of the game as a PNG in the screenshots folder and shows a small card with its name ([Screenshots](../modules/apps/game.md#screenshots)). Anywhere, the title included. A dwe improvement. |
| `debug_time_day/dusk/night` | 1 / 2 / 3 | — | — | Development views (`dwe-game --map`). |
| `debug_next_map` | N | — | — | Development views. |

> **Keyboard and the name box.** `E`/`Q` are letters, so when typing a name they are typed and do not trigger
> `alt`/`extra` (the text is processed before the actions, `flow/options/NamingBox.cpp: NamingBox::press`); those shortcuts remain on the
> gamepad only.

Gamepad buttons are identified by position (`south`, `east`, `west`, `north`, `left_shoulder`,
`right_shoulder`, `start`, `back`, `dpad_*`, stick). The glyph the player sees (X/Cross, ○/Circle, □/Square,
△/Triangle, A/B/X/Y, etc.) is decided by the family's row in the gamepad family table ([below](#input-packages)),
which the prompts read (`packages/engine/ui/src/prompts/PromptGlyphs.cpp`).

## Input packages

Each kind of device is its own package under `packages/engine/`, and `input` puts them together:

| Package | Handles | Owns |
|---|---|---|
| [`input`](../modules/engine/input.md) | Actions | `ActionMap`, `defaultActionMap`, the action ids (`InputActionIds.hpp`), the key codes, `InputState` |
| [`input_keyboard_mouse`](../modules/engine/input_keyboard_mouse.md) | Keyboard and mouse | Keys and mouse buttons held, the pointer's place and whether the player moved it |
| [`input_gamepad`](../modules/engine/input_gamepad.md) | Gamepads | Connected pads, their buttons and axes, the deadzone, a lost pad, and the gamepad family table |
| `input_touch` | Touch screens | The touch controls, which play as a virtual gamepad of the touch family |

The platform's events reach `InputState::handle`, which visits the event (`std::visit` over `platform::Event`) and
hands it to the package that owns that device: keys, mouse buttons, the pointer and the wheel to
`input_keyboard_mouse`, gamepad events to `input_gamepad`, and losing the focus to both. The device package keeps what is
held and says what the event did (a real pointer move, a known pad, a stick half that went past the middle); `InputState`
turns that into the actions pressed this tick and the device used last, which picks the prompts. Each device package also
owns its binding types (`KeyBinding`, `MouseBinding`, `GamepadButtonBinding`, `GamepadAxisBinding`) and reads their
value; `ActionMap` only lists them per action.

Everything the engine knows about a gamepad family (its id in the labels and the scripts, its label in the debug
UI, how it marks its face buttons, what it prints on its buttons, how its stick clicks read, whether it is in use as
soon as it connects) is one row of `input::gamepad::FamilyTable` ([input_gamepad, «The family table»](../modules/engine/input_gamepad.md#the-family-table));
the prompts, the glyphs, the debug UI, the scripts and `InputState` read it. The USB ids a virtual gamepad borrows stay
in `platform`, which attaches it and sits below the input packages.

## How each action is delivered to the game

There are two paths. The full map matters for understanding where to make changes when we change an assignment.

### 1. The UI (modal documents)

`packages/engine/ui_rmlui/src/input/MenuNavigation.cpp:MenuNavigation::step` converts the actions `move_left/right/up/down`, `confirm`, `cancel`
and `menu` into navigation commands (`up`, `down`, `left`, `right`, `confirm`, `cancel`, `menu`) and delivers them
to the modal document on top through its `on_action(document, action)`. If it returns `true`, the UI does not
apply the default action (move focus, confirm the focused element, go back, open the game menu).

Direct access to the bag and to the boxes outside the UI: the shop screens, `naming_box`,
`item_keeper_screen`, `discard_screen`, etc. read specific actions (`wasPressed("alt")`,
`wasPressed("extra")`, `isDown("alt")`) in their `tick`.

### 2. The game and battle

In the field:

- `menu` opens the full pause document (`pause_menu`), with its pages: partner, bag, options,
  save, quit.
- `pause` (Start) shows the simple pause box; `settings` (`Esc` or `F10` on the keyboard, Select on the gamepad) jumps
  directly to the options page, and closes it if it was already open on it.
- `cancel` (`Ctrl` on the keyboard, East on the gamepad) closes the menu.

In battle (`packages/ui_classic/packs/ui_classic/ui/battle/main.lua:on_action` and `apps/game/src/play/session/PlayInputs.cpp:pressBattle`):

- `confirm` chooses the focused command, charges the finisher meter while the aura lasts (`charging` phase) and
  advances the result text boxes.
- `menu` **opens the bag** of the tamer (`open_bag`); in the final box, `confirm` and `cancel` advance the text.
- `cancel` does **not** open the bag: it is consumed
  because otherwise the default `cancel` would close the battle document and end it.
- `extra` (**Q**) triggers the finisher (`BattleScreen::pressFinisher`) when the meter is full.
- A Folder battle's quick commands (`main.lua:choose_command`): `battle_stance_*` (W/A/S/D, the pad's D-pad), `battle_slot_1/2/3/4`
  (1/2/3/4) and `battle_target` (G, R1) order the strip's command directly, with no navigation and no focus; the bar's
  buttons name their key, and in the opening the stance keys also take the stance (`main.lua:on_stance_action`). While a
  menu is open the steps go to it, which ignores them.
- `up`/`down` are consumed for navigation and do not end up opening the pause.
- The battle document does not respond during `intro`, `victory` or `closing` (the poses and the closing).

## `Esc` opens the options; `cancel` is on `Ctrl`

Classic PC uses `Esc` for the pause menu; here `Esc` is the `settings` action — the in-game options menu, which from
the Start pause box or from the field opens `pause_menu` directly on its "Options" page, and closes it if it was
already open on it. So that one press does not trigger two actions at once, `cancel` is on the `Ctrl` pair (left and
right, like the two `Shift` keys of `walk`); `Backspace`, the right click and the gamepad's East also work. The
`{prompt:cancel}` prompts draw the "CTRL" keycap on the keyboard, and the pause box hint ("P Continue  Esc Options") is
shown on the keyboard too. In a battle there are no options to open, so there the hint is "P Continue" and `Esc` also
ends the pause.

The screens the story opens (item bank, shops, discard list, jukebox, trades) have no options page to open, so there `Esc`,
`F10` and the pad's Back also leave, like `cancel` (`PlayInputs::leaveWithEscape`).


## Touch controls (Android)

When a box takes text (naming the partner, a room, a chat line) the game asks for the device's own on-screen keyboard (`Window::setTextInput`, SDL text input, the Android IME); the touch buttons stay as the other way to play the box. In the touch family the naming box (`ui/naming_box`) draws no letters' grid of its own: class `touch` on `#panel` and `#name-box` (`logic.lua: touch_layout`) leaves only the name and two 48 dp buttons, Back (`naming.erase()`) and OK (`naming.accept()`), in the top half of the screen where the keyboard does not cover them; the device's keyboard writes the letters. With a real gamepad (the touch controls hidden, e.g. the AYN Thor) the box keeps its own grid of letters and the device's keyboard stays closed (`text_input_focus.cpp`). A touch on the name's box brings the keyboard back if the player closed it. In the other menus that take text (rooms' search and code, online profile, randomizer) the game tells the window where the field in use is (`Ui::editingField()`: the first visible element with the class `editing`; `Window::setTextInputArea`) and the Game activity has `windowSoftInputMode="adjustPan"`, so Android pans the picture just enough to keep that field above the keyboard.

`TouchControls` ([input_touch](../modules/engine/input_touch.md#touch-controls), drawn by `apps/game/src/touch/touch_controls_drawer.cpp`) is a virtual gamepad over the game when there is no real pad: a floating stick on the left half and round buttons on the right. Buttons only change what is shown and what they send; they never touch game time. Rules the layout keeps in every window shape (cover 2092x1080, inner 2208x1840 either way, DS lower half):

- No two shown buttons overlap, and the empty space between them is at least twice a finger's reach (`reach()`, 0.15 units each side). Every button, reach included, is a 48 dp target at least. Everything stays inside the window (the DS panel in the DS format).
- Select and Start sit together at the top's middle. There is no map button in any format: touching the minimap opens the map. In the DS format Select and Start are gone.
- In the field the hub (partner's device / confirm) sits low on the right; the contextual bubble (talk, read, take) and the hub trade places, the second place being right above the hub; Back shows at the hub's left only with the fan open. The fan (praise, scold, sleep, bag, partner) opens up and to the left.
- Over a menu, a fight, fishing or a title (`careShown` false) every button moves to the window's bottom row: the hub in the corner, Back at its left, then the tamer's bag (fight) or the menu's own actions further left. The stick's resting hint is not drawn there (it would cover the menu's help bar); the stick still starts under the thumb.
- Menu actions: `TouchScene::menuActions = {RightShoulder, West, ...}` (up to 3) shows one button per action the open menu's help bar has that only a pad could do (for example Refresh in Multiplayer > Search rooms is the right shoulder). Each sends that button of the virtual pad and shows only while the menu declares it, never in the field, a fight or the DS panel.
- Touch buttons over a menu (the hook): the open menu declares its pad actions with `element:set_prompt("<action>")` (the same call that draws the help bar's glyph, which leaves the action on the element). Each frame `TouchHud` reads `Ui::promptActions()` (the visible ones of the top modal document), `input::touch::menuActionButtons(actionMap, actions)` keeps the buttons a finger cannot already do (right shoulder `tab_next`, left shoulder `tab_previous`, west `extra`, north `alt`/`menu`; never confirm and cancel, which are the hub and Back, nor the d-pad, Select or Start) in that order, and `TouchScene::menuActions` shows up to 3 in the bottom row, left of Back (right shoulder: circling arrow, left shoulder: L, west: the partner's head, north: the menu sign). A menu needs nothing else: declare the action with `set_prompt` and the button appears (Refresh in Search rooms, the tabs in Settings).
- A screen with buttons of its own: with `TouchScene::ownButtons` every control over the game hides and lets the fingers through (the ones in the DS panel stay). The world map asks for it when its document reports `world_map.fingers` = `own`: it has its tools and a close button at the top right, and one finger drags the map from anywhere.
- The stick over a menu: `TouchScene::menuOpen = ui.capturesInput()` stops a touch from starting the stick, so the whole screen is the menu's (the tabs on the left half of a full-screen Settings answer) and the action buttons, being controls, are tested before the stick anyway. In the field, a fight, fishing and training the stick still takes the left half.

### In the game app

The app's loop (`loop/AppLoop.cpp`) only calls the pieces below once a frame; each lives in `apps/game/src` with its own folder or file.

- `touch_hud/icons/TouchHud.cpp` (`TouchHud`) owns `TouchControls`, the buttons' drawer and the DS panel's ground drawer (the
  same drawer with `setFrameOnly`), and the icons. Before the platform's events `prepare` places the buttons in the
  window (in the DS panel when it is open), reads the battery every 5 s and announces the virtual pad once; during the
  events it takes the fingers on shown buttons; after them `update` drops the mouse events under a held button,
  releases everything when the window loses focus, hides the buttons while a real gamepad is connected, feeds the
  scene (action, menu, menu actions, battle, care buttons) and sends what the buttons asked for to the game as UI
  commands. The fan's bag and partner open the partner menu on its items or status page (`touch/fan_command_routes.hpp`).
- The big button's action is a table of rules, first match wins (`touch/touch_action_rules.cpp`): a training or a
  battle, a menu, or no game in progress confirm; then fishing, then what the field has in reach (talk, a cell to
  take); else praise.
- The buttons' pictures follow the UI skin (`touch/touch_icons.cpp`, data in `touch/touch_icon_sheets.hpp`): the
  concept's set (`ui/touch/icon_*`) for every skin, with the pictures a skin has cut out of its own sheet: the
  original's from the disc's `FI_INFO` (palette 12 for item and player, 13 for the rest), the pixel and devvago looks'
  from their 896-pixel `menu_icons` sheet (128-pixel slots). A sheet drawn larger than its own width (an upscale) is
  cut at the same whole factor.
- `touch/minimap_tap.cpp`: a touch or click on the HUD's minimap is a tap of the virtual pad's left shoulder, the map.
- `text_input_focus.cpp` (`TextInputFocus`): the device's keyboard opens with a naming box, stays closed with a real
  gamepad, comes back with a touch on the name's box (the band from 20% to 40% of the window's height) and is told
  where the field in use is.
- `platform/DeviceMotion.cpp`: each shake since the last frame (at most 4) is one `battle_charge` while a battle is on.
- `ds_panel/` (`DsPanel`): see [UI, «The DS format»](ui.md#the-ds-format). Its settings' entries (`ds_select`, the
  same press as Select on a pad, and `open_dev_menu`) are a table of handlers (`ds_panel/ds_panel_commands.cpp`)
  the UI commands go through first.

Tests: `packages/engine/input_touch/tests/controls/TouchLayoutTests.cpp` and `TouchPressTests.cpp` checks a table of window shapes against every state (field idle/talk/take/fish/fan open, menu, fight, menu with 1 and 3 actions); the hook's mapping (`menuActionButtons`), that over a menu the stick does not start and the tabs on the left half answer, that every action button answers there, and that Back keeps a finger's reach clear of every other button in the fan, menu and fight states, in the cover, inner and upright shapes.
