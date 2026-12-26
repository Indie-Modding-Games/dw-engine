# input_touch

The touch screen as an input device, without SDL and without drawing: the touch controls (a virtual gamepad), finger
scrolling with a fling, the bug report's Select + Start gesture and the DS format's layout of a foldable. It is a
`systems` package (`packages/engine/input_touch`, headers such as `<TouchPad.hpp>`, namespace `dwe::input::touch`) on top of
`core`, `platform` and `input`. The game turns SDL's finger events into `FingerEvent`s
(`apps/game/src/touch/finger_events.cpp`), draws the controls (`apps/game/src/touch/touch_controls_drawer.cpp`) and
gives them the phone's haptic tick (`apps/game/src/platform/android/Haptics.cpp`). The rules the layout keeps are in
[Controls](../../architecture/controls.md#touch-controls-android).

## Folders

| Folder | What it holds |
|---|---|
| `controls` | `TouchControls`, the virtual stick, the hub and its fan, the per-kind visibility table and the layout table |
| `scroll` | `FlingScroller`, its tuning (`FlingTuning`) and the target it scrolls (`ScrollTarget`) |
| `report_chord` | `ReportChord`, the Select + Start hold that asks for a bug report |
| `ds` | `DsLayout`, `dsTarget` and `dsLayout`: how a half open foldable splits its screen |

## Touch controls

What a phone or a tablet shows on its screen, as a gamepad of its own: a floating stick under the left thumb (it
appears where the finger lands on the left half; a short push walks, a push to the stop runs) and a few round buttons
on the right. The fingers on them become `platform::GamepadAxisMoved` and `GamepadButtonChanged` events of one virtual
gamepad (`TouchPadId`, named `TouchPadName`; `connected()` announces it), so the game reads them like any other
gamepad. A finger anywhere else is left to the pointer, and `holdsFinger()` tells the game when a touch belongs to a
button so its pointer events are not passed on.

- **Construction.** `TouchControls(haptic)` takes the tick played when a button is pressed (a `std::function<void()>`);
  the default one plays nothing, which is what the tests use.
- **Fingers.** `handle(FingerEvent, out)` takes a finger's `Down`, `Move`, `Up` or `Cancel` with its id and its
  position normalized to the window (0..1). `releaseAll()` lets go of every button (the window lost the focus, or the
  controls were hidden).
- **Control kinds.** Each `Control` has a `ControlKind`: the hub (the big button), Back, the contextual bubble, the
  fight's bag, the Select and Start pills, a menu action and a fan item. The kind decides how a press is handled
  (`setPressed` switches on it) and when the control is shown: `control_visibility.cpp` is one row per kind, each a
  predicate over the scene (fan open, menu open, fight, DS panel, care shown, action), checked by a `static_assert`
  to cover every kind.
- **The hub's action.** `TouchAction` is what the big button does now, which its icon says: the hand (nothing near:
  the care of the partner), a speech bubble (someone to talk to), a check (a sign or an object to read or take, a
  menu to accept) and the fishing rod.
- **Hub and fan.** `HubFan` is the small state machine behind the hub: the fan of care buttons (praise, scold, sleep,
  bag, partner) is closed or open, and the hub and Back remember what their press meant so their release matches it
  (the hub pressed as the confirm button sends a gamepad release; Back pressed to close the fan sends none). Its
  `placement()` says where the buttons sit: `Field`, `Swapped` (something to talk to, read or take in reach with the
  fan closed: the bubble takes the hub's place under the thumb and the hub the bubble's) or `Menu` (over a menu, a
  fight, fishing or a title every button moves to the window's bottom row, clear of the menu's lists and help bar).
  The fan's commands (`PraiseCommand`, `ScoldCommand`, `SleepCommand`, `BagCommand`, `PartnerCommand`) are named
  once in `fan_commands.hpp`; `takeCommands()` gives the ones asked for since the last call. They are the fan's own
  names, not UI commands: the game maps each one to its contract command (`apps/game/src/touch/fan_command_routes.hpp`:
  `praise`, `scold`, `sleep`, and `open_partner_menu` on the items or status page) and sends it through the command
  router while a game plays.
- **Layout.** `touch_layout.cpp` is a data table: one row per fixed control (kind, button, tint, size and an anchor:
  the hub, the bottom row or the top's middle, plus an offset in units), then the generated menu-action row and the
  fan's arc. One unit is a button's side; `touch_constants.hpp` holds every size, distance, tint and timing.
  `layout(width, height)` places the buttons for a window in pixels; `frame().setArea` limits them to a part of the window
  (the DS format's lower half; empty means the whole window, `inPanel()` says which), and `frame().setSizing` holds
  the player's size and opacity. Both apply from the next `layout()`; `frame()` (`TouchLayout`) also gives the
  controls and their places.
- **Reach.** `frame().reach()` is how far a finger reaches past a button's edge, in pixels: the buttons are used by feel, and
  two buttons whose edges are closer than twice this would share fingers.
- **Menus.** The game sets what it shows with `setScene(TouchScene)` every frame: the action, the care, the fight,
  `menuOpen` (true stops a touch from starting the stick, so the whole screen is the menu's to touch) and
  `menuActions` (one button per pad action the open menu asks for, up to `MaxMenuActions`). `menuActionButtons(map, actions)` turns the menu's declared actions
  (`Ui::promptActions`) into those buttons: the ones a thumb cannot already do (Accept and Back are the hub and Back,
  the d-pad is the menu's touch, Select and Start are the pills), shoulders first, then the face buttons, each once.
- **The stick.** `VirtualStick` grabs the finger that lands in the stick's zone (the left half, or the band under a
  menu in the DS panel), sends the axes past a dead zone and `walk` for a short push, follows the finger when it goes
  far, and sends zero axes when let go. `stick()` gives what to draw: the resting place, and while held, the center
  and the knob. In the DS panel, and over a menu, the resting hint is not drawn (it would cover the menu's help bar);
  the stick still starts under the thumb.
- **Fading.** `IdleFade` gives how visible the buttons are: full while the screen is touched, and a quiet outline a
  few seconds after the last touch, so they do not cover the game. It also eases every button's glow, the press
  animation (`Control::glow`, 0..1).

## Layout editor

The player can move and size the touch controls (Android). The touch console's settings panel has **Layout**: the
game keeps running under it, the controls show in their field look, and a finger on a control picks it (it lights up)
and drags it. The bar at the top sizes the picked one (**Smaller**, **Bigger**, 60 % to 160 % in 10 % steps), splits
its group so each button moves alone or joins it back (**Split / join**), and puts this orientation back as the game
places it (**Reset**). **Done**, or Esc, keeps the layout in the settings file. Landscape and portrait keep their own
layout; a turn of the phone shows the other one.

- **Groups.** `TouchLayoutTweaks` (`src/controls/TouchLayoutTweaks.hpp`) sits on top of the fixed table: the hub
  cluster (hub, Back, bubble, fight bag and the fan around them), the pills (Select, Start, with the menu's actions
  following their middle) and the stick's resting place. A group moves and scales as one; split, the hub's and the
  pills' buttons each keep their own offset and size on top of the group's. The menu's action row is not moved.
- **Units.** Offsets are in layout units (a button's side, `frame().unit()`), so a layout keeps its look on another
  screen size. `applyTweaks` runs after `layoutShapes` inside `TouchLayout::fit`, so the reach, the stick zone and
  the drawing all follow the moved buttons.
- **File.** `app.touch_layout` in the settings file, one line: `touch1`, then `L` and `P`, each with the three groups
  (`x y scale`), the three split flags (`0`/`1`) and the six own tweaks (hub, Back, bubble, fight bag, Select, Start). A line
  that does not read is logged and the fixed layout is used; no line is the fixed layout.
- **Game side.** `TouchHud::startEditing` routes fingers to `TouchLayoutEditor` instead of the controls (mouse events
  are dropped while a control is held); `TouchLayoutController` (`apps/game/src/touch_hud/TouchLayoutController.cpp`)
  answers the bar's commands (`touch_layout_edit`, `_resize`, `_split`, `_reset`, `_done`). The bar is the
  `touch_layout_editor` document, with a look in each skin.

## Scrolling with a fling

`FlingScroller` is one finger-scroll physics shared by the UI's lists (RmlUi) and the first start's screen (Dear ImGui).
It moves a `ScrollTarget` (`offset()`, `maxOffset()`, `scrollTo()`), which each side adapts: `ui::TouchFling`
(`packages/engine/ui/src/UiTouchFling.hpp`, driven by `RmlTouchScroll` in `packages/engine/ui_rmlui/src/touch_scroll/`)
and `ImGuiTouchScroll::dragWindow` in `apps/game/src/touch/ImGuiTouchScroll.cpp`.

- `press` remembers where the finger landed; `move` returns `DragStep::Started` on the move that passes the threshold
  (along the scroll axis, and at least as far along as across), `Continued` after it and `None` before it.
- While dragging, the offset follows the finger from the press (`DragAnchor::Press`) or from the last move
  (`LastMove`), clamped to the content. Each move samples the speed, smoothed by `keptSpeed` and clamped to
  `maxDragSpeed`, over the time since the last scroll or since the last move (`SpeedWindow`), never shorter than
  `minSampleSeconds`; a sample over no time is skipped.
- `release` starts a fling when the finger moved and let go within `maxRestSeconds` of its last move with at least
  `minFlingSpeed` (clamped to `maxFlingSpeed`); otherwise it stops. `coast(target, seconds)` moves the fling and slows
  it by `e^(-decayPerSecond t)`; it stops under `stopSpeed`, when a step cannot move, or at an edge with `stopAtEdge`.
- `stopFling()` ends a fling (a wheel turn, a new press); `stop()` forgets the press too.

Each side keeps its own numbers:

| Tuning | UI lists (`RmlFlingTuning`) | First start (`ImGuiFlingTuning`) |
|---|---|---|
| Drag threshold | 10 dp (times the density at the press) | The caller's, in pixels |
| Axis rule | Along at least as far as across | Vertical only (across is 0) |
| Drag anchor | Last move | Press |
| Speed window | Since the last scroll | Since the last move |
| Shortest sample | None (samples over no time skipped) | 1/240 s |
| Kept speed per sample | 0.5 | 0.4 |
| Most drag speed | No limit | 7000 px/s |
| Longest rest before release | 0.08 s | No limit |
| Least fling speed | 300 px/s | 30 px/s |
| Most fling speed | 8000 px/s | 7000 px/s |
| Slowing | `e^(-4.5 t)` | `e^(-3.5 t)` |
| Stop speed | 30 px/s | 30 px/s |
| Stops at an edge | No (stops when a step cannot move) | Yes |

## The bug report gesture

`ReportChord::tick` is fed each tick with whether Select and Start went down and are down. Each of them opens a menu
by itself, so a press waits `GraceSeconds` before it is passed on (`ReportChordStep::select`, `start`); if the other
joins in that time neither is, and when both have been held `HoldSeconds` the step says `report` (once per hold).
Disabled, every press passes straight through. See [Controls](../../architecture/controls.md).

## The DS format

A foldable half open (its hinge from 30° up to 147.5°: measured on a foldable whose sensor steps by 5°, reads 145°
in the DS pose and 155° held wide) with its big screen upright (at least 1400 pixels wide and taller than wide) plays
like a DS: the game takes the top half, a hinge strip covers the crease and the bottom half is the companion panel and
the touch buttons. `dsTarget(width, height, angle)` is 1 in that pose and 0 otherwise, and
`dsLayout(width, height, progress)` gives the rows in pixels from the window's top (`gameHeight` rounded to 16,
`hingeTop`, `hingeHeight`, `panelTop`, `panelHeight`); a progress under 1 closes the halves up (the game passes
`dsTarget` as it is).
With a menu open in the panel, its bottom `MenuBandFraction` stays free of it: the stick and the contextual buttons
live there, so the partner keeps walking on the game's half while the menu is read.

The hinge's angle, the battery and the shake count come from Android (`apps/game/src/platform/android/DeviceSensors.cpp`,
see [Android](../../architecture/android.md)).

## The safe area

The insets of `frame().setArea(area, insets)` (left, top, right, bottom) lay the buttons and the stick out in the part of the window (or of the DS
panel) that no cut-out or system bar covers; a side's inset is cut to a quarter of the window. The stick still starts from a
finger on the cut-out's own strip. The game asks the system each frame (`platform::Window::safeInsets`, `SafeArea` in
`apps/game/src/platform/`), and gives the same insets to the [HUD](../../architecture/ui.md#the-safe-area). The console
command `safe_area("90 0 0 0")` makes them up, left, top, right and bottom in pixels, and `safe_area("")` goes back to
the system's.

## Tests

`dwe_input_touch_tests`: the fling physics (`tests/scroll`), the controls' layout against a table of window shapes in
every state and the player's layout tweaks with their text (`tests/controls`, described in [Controls](../../architecture/controls.md#touch-controls-android)), the
report gesture (`tests/report_chord`) and the DS split (`tests/ds`). The UI's own tuning is pinned in
`packages/engine/ui/tests/touch_scroll_tests.cpp`.
