#include <ActionMap.hpp>
#include <InputActionIds.hpp>
#include <InputKeys.hpp>

namespace dwe::input {

using platform::GamepadAxis;
using platform::GamepadButton;
using platform::MouseButton;

namespace {

void bindMenuKeys(ActionMap& map) {
  // The first key of an action is the one its button prompts show: the space bar confirms. `F` is a
  // second confirm, the interact key next to `WASD` (apps/docs/architecture/controls.md): it stays
  // after Space so the prompts keep naming the space bar.
  map.bind(actions::Confirm, KeyBinding{keys::Space});
  map.bind(actions::Confirm, KeyBinding{keys::Return});
  map.bind(actions::Confirm, KeyBinding{keys::F});
  map.bind(actions::Confirm, MouseBinding{MouseButton::Left});
  map.bind(actions::Confirm, GamepadButtonBinding{GamepadButton::South});

  // Cancel is the Ctrl pair on the keyboard (and Backspace, the mouse's right button and the pad's
  // East elsewhere): `Escape` opened it too, until the keyboard's quick options took that key —
  // pressing `Escape` on a menu would have fired `menu`-like settings and cancel at once.
  map.bind(actions::Cancel, KeyBinding{keys::LeftCtrl});
  map.bind(actions::Cancel, KeyBinding{keys::RightCtrl});
  map.bind(actions::Cancel, KeyBinding{keys::Backspace});
  map.bind(actions::Cancel, MouseBinding{MouseButton::Right});
  map.bind(actions::Cancel, GamepadButtonBinding{GamepadButton::East});

  // The original's pad: Triangle opens the game menu on the field (game_menu.c: addGameMenu) and
  // Start pauses the game (utils2.c: handlePause). Where there is no game to pause (the title, a
  // movie, a naming box) Start does what the original's Start does there, through `pause`. In
  // battle the same `menu` opens the tamer's bag (battle_tick.c), as the field's menu shows it.
  map.bind(actions::Menu, KeyBinding{keys::Tab});
  map.bind(actions::Menu, GamepadButtonBinding{GamepadButton::North});

  map.bind(actions::Pause, KeyBinding{keys::P});
  map.bind(actions::Pause, GamepadButtonBinding{GamepadButton::Start});

  // The game's options while playing (apps/docs/modules/apps/game.md, «In-game options»): the game
  // menu opens straight on its options page, also from Start's pause. The original's Select had no
  // use on the field; on the keyboard `Escape` (the classic PC pause key) and `F10` take it: once
  // opens the options page, once more closes it back to the field.
  map.bind(actions::Settings, KeyBinding{keys::Escape});
  map.bind(actions::Settings, KeyBinding{keys::F10});
  map.bind(actions::Settings, GamepadButtonBinding{GamepadButton::Back});

  // The island map (a dwe improvement; apps/game world_map.hpp): M, or the pad's left shoulder,
  // which the original's field leaves without a use.
  map.bind(actions::WorldMap, KeyBinding{keys::M});
  map.bind(actions::WorldMap, GamepadButtonBinding{GamepadButton::LeftShoulder});
}

void bindMovement(ActionMap& map) {
  // The field's movement. The pad's D-pad does not walk: in a Folder battle it picks the stances
  // (bindBattleKeys), and on the field the left stick walks (apps/docs/architecture/controls.md).
  map.bind(actions::MoveLeft, KeyBinding{keys::A});
  map.bind(actions::MoveLeft, KeyBinding{keys::Left});
  map.bind(actions::MoveLeft, GamepadAxisBinding{.axis = GamepadAxis::LeftX, .direction = -1.0F});

  map.bind(actions::MoveRight, KeyBinding{keys::D});
  map.bind(actions::MoveRight, KeyBinding{keys::Right});
  map.bind(actions::MoveRight, GamepadAxisBinding{.axis = GamepadAxis::LeftX, .direction = 1.0F});

  map.bind(actions::MoveUp, KeyBinding{keys::W});
  map.bind(actions::MoveUp, KeyBinding{keys::Up});
  map.bind(actions::MoveUp, GamepadAxisBinding{.axis = GamepadAxis::LeftY, .direction = -1.0F});

  map.bind(actions::MoveDown, KeyBinding{keys::S});
  map.bind(actions::MoveDown, KeyBinding{keys::Down});
  map.bind(actions::MoveDown, GamepadAxisBinding{.axis = GamepadAxis::LeftY, .direction = 1.0F});
}

// The menus' directions that hold on every screen. The movement keys and the cross join them where
// the screen leaves them free (ui::InputFeed), so neither is bound here: in a battle they pick the
// stances (apps/docs/architecture/controls.md).
void bindNavDirections(ActionMap& map) {
  map.bind(actions::NavUp, KeyBinding{keys::Up});
  map.bind(actions::NavUp, GamepadAxisBinding{.axis = GamepadAxis::LeftY, .direction = -1.0F});

  map.bind(actions::NavDown, KeyBinding{keys::Down});
  map.bind(actions::NavDown, GamepadAxisBinding{.axis = GamepadAxis::LeftY, .direction = 1.0F});

  map.bind(actions::NavLeft, KeyBinding{keys::Left});
  map.bind(actions::NavLeft, GamepadAxisBinding{.axis = GamepadAxis::LeftX, .direction = -1.0F});

  map.bind(actions::NavRight, KeyBinding{keys::Right});
  map.bind(actions::NavRight, GamepadAxisBinding{.axis = GamepadAxis::LeftX, .direction = 1.0F});

  map.bind(actions::CrossUp, GamepadButtonBinding{GamepadButton::DpadUp});
  map.bind(actions::CrossDown, GamepadButtonBinding{GamepadButton::DpadDown});
  map.bind(actions::CrossLeft, GamepadButtonBinding{GamepadButton::DpadLeft});
  map.bind(actions::CrossRight, GamepadButtonBinding{GamepadButton::DpadRight});
}

// A Folder battle's quick commands (apps/docs/architecture/controls.md): the stances on the letters
// and the pad's D-pad (the cross of the action bar), the techniques' slots on the number keys, and
// the next foe on E and the pad's right shoulder, whose walk is the field's alone.
void bindBattleKeys(ActionMap& map) {
  map.bind(actions::BattleStanceAggressive, KeyBinding{keys::W});
  map.bind(actions::BattleStanceAggressive, GamepadButtonBinding{GamepadButton::DpadUp});
  map.bind(actions::BattleStanceHold, KeyBinding{keys::A});
  map.bind(actions::BattleStanceHold, GamepadButtonBinding{GamepadButton::DpadLeft});
  map.bind(actions::BattleStanceDistance, KeyBinding{keys::D});
  map.bind(actions::BattleStanceDistance, GamepadButtonBinding{GamepadButton::DpadRight});
  map.bind(actions::BattleStanceDefend, KeyBinding{keys::S});
  map.bind(actions::BattleStanceDefend, GamepadButtonBinding{GamepadButton::DpadDown});

  map.bind(actions::BattleSlot1, KeyBinding{keys::Digit1});
  map.bind(actions::BattleSlot2, KeyBinding{keys::Digit2});
  map.bind(actions::BattleSlot3, KeyBinding{keys::Digit3});
  map.bind(actions::BattleSlot4, KeyBinding{keys::Digit4});
  map.bind(actions::BattleSlot4, KeyBinding{keys::Digit4});

  // The next foe: G, a key with no other binding (E is the options' tabs', Q the finisher's), and
  // the pad's right shoulder, whose walk is the field's alone.
  map.bind(actions::BattleTarget, KeyBinding{keys::G});
  map.bind(actions::BattleTarget, GamepadButtonBinding{GamepadButton::RightShoulder});
}

// The card duel's table (apps/docs/architecture/controls.md), a screen of its own: its letters and
// the pad's free buttons mean nothing else there.
void bindCardDuelKeys(ActionMap& map) {
  map.bind(actions::CardCharge, KeyBinding{keys::D});
  map.bind(actions::CardCharge, GamepadButtonBinding{GamepadButton::LeftShoulder});
  map.bind(actions::CardRedraw, KeyBinding{keys::C});
  map.bind(actions::CardRedraw, GamepadButtonBinding{GamepadButton::RightShoulder});
  map.bind(actions::CardLook, KeyBinding{keys::V});
  map.bind(actions::CardLook, GamepadButtonBinding{GamepadButton::West});
  map.bind(actions::CardMenu, KeyBinding{keys::Escape});
  map.bind(actions::CardMenu, GamepadButtonBinding{GamepadButton::Back});
}

// The deck builder's (apps/docs/architecture/controls.md), which only its screen takes; it leaves
// with the duel table's menu key.
void bindDeckKeys(ActionMap& map) {
  map.bind(actions::DeckRemove, KeyBinding{keys::Delete});
  map.bind(actions::DeckRemove, GamepadButtonBinding{GamepadButton::West});
  map.bind(actions::DeckSide, KeyBinding{keys::Tab});
  map.bind(actions::DeckSide, GamepadButtonBinding{GamepadButton::North});
  map.bind(actions::DeckFilters, KeyBinding{keys::V});
  map.bind(actions::DeckFilters,
           GamepadAxisBinding{.axis = GamepadAxis::LeftTrigger, .direction = 1.0F});
  map.bind(actions::DeckComplete, KeyBinding{keys::A});
  map.bind(actions::DeckComplete, GamepadButtonBinding{GamepadButton::RightStick});
  map.bind(actions::DeckRename, KeyBinding{keys::R});
  map.bind(actions::DeckMenu, KeyBinding{keys::M});
  map.bind(actions::DeckMenu,
           GamepadAxisBinding{.axis = GamepadAxis::RightTrigger, .direction = 1.0F});
  map.bind(actions::DeckPagePrevious, KeyBinding{keys::PageUp});
  map.bind(actions::DeckPagePrevious,
           GamepadAxisBinding{.axis = GamepadAxis::RightY, .direction = -1.0F});
  map.bind(actions::DeckPageNext, KeyBinding{keys::PageDown});
  map.bind(actions::DeckPageNext,
           GamepadAxisBinding{.axis = GamepadAxis::RightY, .direction = 1.0F});
}

// The world map's tools (apps/docs/architecture/controls.md), which only its screen takes. Plus and
// minus are where the US, Spanish and German keyboards have them, and on the number pad.
void bindWorldMapKeys(ActionMap& map) {
  for (const auto key : {keys::Equals, keys::RightBracket, keys::KeypadPlus, keys::PageUp}) {
    map.bind(actions::MapZoomIn, KeyBinding{key});
  }
  for (const auto key : {keys::Minus, keys::Slash, keys::KeypadMinus, keys::PageDown}) {
    map.bind(actions::MapZoomOut, KeyBinding{key});
  }
  map.bind(actions::MapZoomIn,
           GamepadAxisBinding{.axis = GamepadAxis::RightTrigger, .direction = 1.0F});
  map.bind(actions::MapZoomOut,
           GamepadAxisBinding{.axis = GamepadAxis::LeftTrigger, .direction = 1.0F});
  map.bind(actions::MapHome, KeyBinding{keys::H});
  map.bind(actions::MapHome, GamepadButtonBinding{GamepadButton::LeftStick});
  map.bind(actions::MapGoal, KeyBinding{keys::G});
  map.bind(actions::MapGoal, GamepadButtonBinding{GamepadButton::North});
  map.bind(actions::MapFilters, KeyBinding{keys::V});
  map.bind(actions::MapFilters, GamepadButtonBinding{GamepadButton::West});
  map.bind(actions::MapSearch, KeyBinding{keys::B});
  map.bind(actions::MapSearch, GamepadButtonBinding{GamepadButton::RightStick});
  map.bind(actions::MapLegend, KeyBinding{keys::L});
  map.bind(actions::MapLegend, GamepadButtonBinding{GamepadButton::Back});
  map.bind(actions::MapFriend, KeyBinding{keys::Tab});
  map.bind(actions::MapFriend, GamepadButtonBinding{GamepadButton::RightShoulder});
  map.bind(actions::MapBack, KeyBinding{keys::Escape});
  map.bind(actions::MapBack, KeyBinding{keys::SystemBack});

  map.bind(actions::MapPanLeft,
           GamepadAxisBinding{.axis = GamepadAxis::RightX, .direction = -1.0F});
  map.bind(actions::MapPanRight,
           GamepadAxisBinding{.axis = GamepadAxis::RightX, .direction = 1.0F});
  map.bind(actions::MapPanUp, GamepadAxisBinding{.axis = GamepadAxis::RightY, .direction = -1.0F});
  map.bind(actions::MapPanDown, GamepadAxisBinding{.axis = GamepadAxis::RightY, .direction = 1.0F});
}

void bindFaceButtons(ActionMap& map) {
  // Held while moving: walk instead of running. Running is the default, as in the original, where
  // R1 walked. Only the shoulder (and Shift on the keyboard): the west button belongs to `extra`
  // alone, so holding it no longer walks (apps/docs/architecture/controls.md).
  map.bind(actions::Walk, KeyBinding{keys::LeftShift});
  map.bind(actions::Walk, KeyBinding{keys::RightShift});
  map.bind(actions::Walk, GamepadButtonBinding{GamepadButton::RightShoulder});
  // The touch stick's gentle push (apps/docs/modules/engine/input.md, «Walking on a touch screen»).
  map.bind(actions::Walk, GamepadButtonBinding{GamepadButton::LeftStick});

  // The original pad's other two face buttons (dw/input.h: ALT_BUTTON, the circle on the American
  // version, and the square, 0x80). On the pad `alt` takes the north button because the east one is
  // `cancel` here. On the keyboard they live on `E` and `Q` for one-hand play: in the naming box
  // `takeTyping` runs before the actions (naming_box.cpp), so typing `e` or `q` writes a letter and
  // does not fire the shortcut; the pad keeps the shortcuts because its buttons don't type
  // (apps/docs/architecture/controls.md, «Modern keyboard (one or two hands)»).
  map.bind(actions::Alt, KeyBinding{keys::E});
  map.bind(actions::Alt, GamepadButtonBinding{GamepadButton::North});

  map.bind(actions::Extra, KeyBinding{keys::Q});
  map.bind(actions::Extra, GamepadButtonBinding{GamepadButton::West});

  // The tabs of a menu page that has them (the options): Q and E, the keys of `extra` and `alt`,
  // and the pad's shoulders, which a menu leaves free (`world_map` and `walk` only act on the
  // field). ui::Navigation turns them into the steps tab_previous and tab_next.
  map.bind(actions::TabPrevious, KeyBinding{keys::Q});
  map.bind(actions::TabPrevious, GamepadButtonBinding{GamepadButton::LeftShoulder});
  map.bind(actions::TabNext, KeyBinding{keys::E});
  map.bind(actions::TabNext, GamepadButtonBinding{GamepadButton::RightShoulder});
}

void bindImprovements(ActionMap& map) {
  // Quick battles (a dwe improvement; apps/game battle_speed.hpp): switches a fight between the
  // original's speed and twice it. R, and the pad's right trigger, which the original's fights
  // leave without a use.
  map.bind(actions::BattleSpeed, KeyBinding{keys::R});
  map.bind(actions::BattleSpeed,
           GamepadAxisBinding{.axis = GamepadAxis::RightTrigger, .direction = 1.0F});

  // The rules of the minigame on screen (a dwe improvement; apps/game
  // packages/features/shop_job): H, and the pad's left trigger, which the field leaves
  // without a use. F1 is the console's.
  map.bind(actions::Help, KeyBinding{keys::H});
  map.bind(actions::Help, GamepadAxisBinding{.axis = GamepadAxis::LeftTrigger, .direction = 1.0F});

  // Asks the nearest other player for an item trade in a co-op game (a dwe improvement; apps/game
  // coop_trades.hpp): T, and the pad's right stick press, which the original's pad never had.
  map.bind(actions::Trade, KeyBinding{keys::T});
  map.bind(actions::Trade, GamepadButtonBinding{GamepadButton::RightStick});

  // The care menu (apps/docs/guides/quality-of-life.md): C, and the pad's D-pad up, which the
  // field leaves free.
  map.bind(actions::Care, KeyBinding{keys::C});

  // A screenshot of the game (a dwe improvement; apps/game ScreenshotTaker.hpp): F8, and Print
  // Screen where the desktop leaves it to the game.
  map.bind(actions::Screenshot, KeyBinding{keys::F8});
  map.bind(actions::Screenshot, KeyBinding{keys::PrintScreen});
  map.bind(actions::Care, GamepadButtonBinding{GamepadButton::DpadUp});

  // The poop kit's pickup in reach (apps/docs/reference/poop-care.md): X, and the pad's D-pad
  // down, which only a Folder battle reads.
  map.bind(actions::Scoop, KeyBinding{keys::X});
  map.bind(actions::Scoop, GamepadButtonBinding{GamepadButton::DpadDown});

  // Held while running: sprint. Left Alt, and the pad's right trigger, which only a fight reads.
  map.bind(actions::Sprint, KeyBinding{keys::LeftAlt});
  map.bind(actions::Sprint,
           GamepadAxisBinding{.axis = GamepadAxis::RightTrigger, .direction = 1.0F});
}

void bindDebugKeys(ActionMap& map) {
  map.bind(actions::DebugConsole, KeyBinding{keys::Grave});
  map.bind(actions::DebugConsole, KeyBinding{keys::F1});

  // The hidden developer menu (apps/game dev_menu_screen.hpp): Ctrl+Shift+F9 together, read from
  // these three (Ctrl+Shift+F10 would open the options too, as F10 is `settings`).
  map.bind(actions::DevMenu, KeyBinding{keys::F9});
  map.bind(actions::DevMenuCtrl, KeyBinding{keys::LeftCtrl});
  map.bind(actions::DevMenuCtrl, KeyBinding{keys::RightCtrl});
  map.bind(actions::DevMenuShift, KeyBinding{keys::LeftShift});
  map.bind(actions::DevMenuShift, KeyBinding{keys::RightShift});

  // Writes a bug report of the game being played (apps/docs/guides/vertical-slice.md).
  map.bind(actions::ReportBug, KeyBinding{keys::F12});

  // The field map's debug overlay: collision, exits and NPC slots over the field
  // (apps/docs/guides/remote-control.md).
  map.bind(actions::DebugMapOverlay, KeyBinding{keys::F3});

  // Development views (dwe-game --map): fade to a time of day, show the next map.
  map.bind(actions::DebugTimeDay, KeyBinding{keys::Digit1});
  map.bind(actions::DebugTimeDusk, KeyBinding{keys::Digit2});
  map.bind(actions::DebugTimeNight, KeyBinding{keys::Digit3});
  map.bind(actions::DebugNextMap, KeyBinding{keys::N});
}

} // namespace

ActionMap defaultActionMap() {
  ActionMap map;
  bindMenuKeys(map);
  bindMovement(map);
  bindNavDirections(map);
  bindBattleKeys(map);
  bindCardDuelKeys(map);
  bindDeckKeys(map);
  bindWorldMapKeys(map);
  bindFaceButtons(map);
  bindImprovements(map);
  bindDebugKeys(map);
  return map;
}

} // namespace dwe::input
