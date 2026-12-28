#include <ActionMap.hpp>
#include <InputKeys.hpp>
#include <UiGlyphArt.hpp>
#include <UiPrompts.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

#include "GameTexts.hpp"
#include "ShippedLanguages.hpp"

namespace dwe::ui {

using fixture::GameTexts;
using input::DeviceKind;
using platform::GamepadFamily;
using platform::KeyCode;

TEST_CASE("prompts name the control of the device in use, in the game pack's words") {
  const input::ActionMap map = input::defaultActionMap();
  const GameTexts texts{"es"};
  const localization::Catalog& labels = *texts.catalog;
  // The space bar is the first key of confirm.
  CHECK(promptLabel(map, DeviceKind::KeyboardMouse, GamepadFamily::Xbox, "confirm", labels) ==
        "Espacio");
  // Cancel takes both Ctrls: the prompt names the pair, not the left one.
  CHECK(promptLabel(map, DeviceKind::KeyboardMouse, GamepadFamily::Xbox, "cancel", labels) ==
        "Ctrl");
  CHECK(promptLabel(map, DeviceKind::KeyboardMouse, GamepadFamily::Xbox, "menu", labels) == "Tab");
  CHECK(promptLabel(map, DeviceKind::Gamepad, GamepadFamily::Xbox, "confirm", labels) == "A");
  CHECK(promptLabel(map, DeviceKind::Gamepad, GamepadFamily::PlayStation, "confirm", labels) ==
        "Cruz");
  CHECK(promptLabel(map, DeviceKind::Gamepad, GamepadFamily::PlayStation, "cancel", labels) ==
        "Círculo");
  // The same position is labelled B on Nintendo gamepads.
  CHECK(promptLabel(map, DeviceKind::Gamepad, GamepadFamily::Nintendo, "confirm", labels) == "B");
  // Start pauses; the game menu is the north button, Triangle on the original's pad.
  CHECK(promptLabel(map, DeviceKind::Gamepad, GamepadFamily::Steam, "pause", labels) == "Menú");
  CHECK(promptLabel(map, DeviceKind::Gamepad, GamepadFamily::Generic, "pause", labels) == "Start");
  CHECK(promptLabel(map, DeviceKind::Gamepad, GamepadFamily::Steam, "menu", labels) == "Y");
  CHECK(
      promptLabel(map, DeviceKind::Gamepad, GamepadFamily::Xbox, "debug_console", labels).empty());
  CHECK(promptLabel(map, DeviceKind::Gamepad, GamepadFamily::Xbox, "unknown", labels).empty());
}

TEST_CASE("prompts follow rebinding") {
  input::ActionMap map;
  const GameTexts texts{"es"};
  const localization::Catalog& labels = *texts.catalog;
  map.bind("confirm", input::MouseBinding{platform::MouseButton::Left});
  map.bind("confirm", input::GamepadAxisBinding{.axis = platform::GamepadAxis::RightTrigger,
                                                .direction = 1.0F});
  CHECK(promptLabel(map, DeviceKind::KeyboardMouse, GamepadFamily::Xbox, "confirm", labels) ==
        "Clic izquierdo");
  CHECK(promptLabel(map, DeviceKind::Gamepad, GamepadFamily::Xbox, "confirm", labels) ==
        "Gatillo derecho");
  // The first control of the side is the one named, a key or a mouse button.
  map.bind("confirm", input::KeyBinding{input::keys::E});
  CHECK(promptLabel(map, DeviceKind::KeyboardMouse, GamepadFamily::Xbox, "confirm", labels) ==
        "Clic izquierdo");
  map = input::ActionMap{};
  map.bind("confirm", input::KeyBinding{input::keys::E});
  map.bind("confirm", input::MouseBinding{platform::MouseButton::Left});
  CHECK(promptLabel(map, DeviceKind::KeyboardMouse, GamepadFamily::Xbox, "confirm", labels) == "E");
}

TEST_CASE("a prompt can name a control of its own, on whatever device is in use") {
  const input::ActionMap map = input::defaultActionMap();
  const GameTexts texts{"es"};
  const localization::Catalog& labels = *texts.catalog;
  const auto label = [&](DeviceKind device, std::string_view control) {
    return promptLabel(map, device, GamepadFamily::Xbox, control, labels);
  };
  CHECK(label(DeviceKind::Gamepad, "control:key:space") == "Espacio");
  CHECK(label(DeviceKind::KeyboardMouse, "control:gamepad:south") == "A");
  CHECK(label(DeviceKind::KeyboardMouse, "control:gamepad:left_stick_up") ==
        label(DeviceKind::Gamepad, "control:gamepad:left_stick_down"));
  CHECK(label(DeviceKind::KeyboardMouse, "control:key:keypad_7").contains('7'));
}

TEST_CASE("a modifier bound on both sides is named once, and one side alone by its side") {
  const GameTexts texts{"es"};
  const localization::Catalog& labels = *texts.catalog;
  input::ActionMap map;
  map.bind("walk", input::KeyBinding{input::keys::RightShift});
  CHECK(promptControl(map, DeviceKind::KeyboardMouse, "walk") == "key:right_shift");
  CHECK(promptLabel(map, DeviceKind::KeyboardMouse, GamepadFamily::Xbox, "walk", labels) ==
        "Mayús der.");
  map.bind("walk", input::KeyBinding{input::keys::LeftShift});
  CHECK(promptControl(map, DeviceKind::KeyboardMouse, "walk") == "key:shift");
  CHECK(promptLabel(map, DeviceKind::KeyboardMouse, GamepadFamily::Xbox, "walk", labels) ==
        "Mayús");
  CHECK(promptGlyph(map, DeviceKind::KeyboardMouse, GamepadFamily::Xbox, "walk", labels).symbol ==
        "MAYUS");
  map.bind("cancel", input::KeyBinding{input::keys::LeftCtrl});
  CHECK(promptLabel(map, DeviceKind::KeyboardMouse, GamepadFamily::Xbox, "cancel", labels) ==
        "Ctrl izq.");
}

TEST_CASE("controls have stable names, and labels fall back to them") {
  CHECK(keyControl(input::keys::A) == "key:a");
  CHECK(keyControl(input::keys::Space) == "key:space");
  CHECK(keyControl(30) == "key:1");
  CHECK(keyControl(39) == "key:0");
  CHECK(keyControl(input::keys::F1) == "key:f1");
  CHECK(keyControl(69) == "key:f12");
  CHECK(keyControl(1000) == "key:1000");
  CHECK(gamepadButtonControl(platform::GamepadButton::DpadUp) == "gamepad:dpad_up");

  const GameTexts english{"en"};
  const localization::Catalog& labels = *english.catalog;
  CHECK(controlLabel("key:space", GamepadFamily::Xbox, labels) == "Space");
  CHECK(controlLabel("key:enter", GamepadFamily::Xbox, labels) == "Enter");
  CHECK(controlLabel("key:q", GamepadFamily::Xbox, labels) == "Q");
  CHECK(controlLabel("key:f5", GamepadFamily::Xbox, labels) == "F5");
  CHECK(controlLabel("key:1000", GamepadFamily::Xbox, labels) == "key:1000");
  CHECK(controlLabel("gamepad:south", GamepadFamily::Xbox, labels) == "A");
  CHECK(controlLabel("gamepad:south", GamepadFamily::PlayStation, labels) == "Cross");
  CHECK(controlLabel("gamepad:dpad_up", GamepadFamily::PlayStation, labels) == "D-pad up");
  // The touch menu has its own wording, and a family without a label falls back to the generic one.
  CHECK(controlLabel("gamepad:back", GamepadFamily::Touch, labels) == "Back");
  CHECK(controlLabel("gamepad:start", GamepadFamily::Touch, labels) == "Menu");
  CHECK(controlLabel("gamepad:right_shoulder", GamepadFamily::Touch, labels) == "R");
  CHECK(controlLabel("gamepad:back", GamepadFamily::Generic, labels) == "Select");
  // Nothing in any catalog: a readable name, never the raw id.
  CHECK(controlLabel("gamepad:left_paddle", GamepadFamily::Touch, labels) == "left paddle");
}

namespace {

bool contains(std::string_view text, std::string_view part) {
  return text.find(part) != std::string_view::npos;
}

} // namespace

TEST_CASE("a glyph draws the key or button of the device in use, in its family's style") {
  const input::ActionMap map = input::defaultActionMap();
  const GameTexts english{"en"};
  const localization::Catalog& labels = *english.catalog;
  const auto glyph = [&](DeviceKind device, GamepadFamily family, std::string_view action) {
    return promptGlyph(map, device, family, action, labels);
  };

  // The keyboard: the key bound first, on a cap, whatever gamepad was used before.
  const PromptGlyph space = glyph(DeviceKind::KeyboardMouse, GamepadFamily::PlayStation, "confirm");
  CHECK(space.kind == GlyphKind::Key);
  CHECK(space.label == "Space");
  CHECK(space.symbol == "@space");
  CHECK(glyph(DeviceKind::KeyboardMouse, GamepadFamily::Xbox, "cancel").symbol == "CTRL");
  CHECK(glyph(DeviceKind::KeyboardMouse, GamepadFamily::Xbox, "menu").symbol == "TAB");
  const PromptGlyph settings = glyph(DeviceKind::KeyboardMouse, GamepadFamily::Xbox, "settings");
  CHECK(settings.kind == GlyphKind::Key);
  CHECK(settings.symbol == "ESC");

  // Letters: A at the bottom on one family, on the right on another.
  const PromptGlyph a = glyph(DeviceKind::Gamepad, GamepadFamily::Xbox, "confirm");
  CHECK(a.kind == GlyphKind::Face);
  CHECK(a.face == FaceStyle::Letters);
  CHECK(a.position == "south");
  CHECK(a.symbol == "A");
  CHECK(glyph(DeviceKind::Gamepad, GamepadFamily::Steam, "menu").symbol == "Y");
  CHECK(glyph(DeviceKind::Gamepad, GamepadFamily::Nintendo, "confirm").symbol == "B");
  CHECK(glyph(DeviceKind::Gamepad, GamepadFamily::Nintendo, "cancel").symbol == "A");

  // The shapes of the original's pad.
  const PromptGlyph cross = glyph(DeviceKind::Gamepad, GamepadFamily::PlayStation, "confirm");
  CHECK(cross.face == FaceStyle::Shapes);
  CHECK(cross.shape == "cross");
  CHECK(cross.symbol == "@cross");
  CHECK(glyph(DeviceKind::Gamepad, GamepadFamily::PlayStation, "cancel").shape == "circle");
  CHECK(glyph(DeviceKind::Gamepad, GamepadFamily::PlayStation, "extra").shape == "square");
  CHECK(glyph(DeviceKind::Gamepad, GamepadFamily::PlayStation, "menu").shape == "triangle");

  // A gamepad the game does not know: the button's position only.
  const PromptGlyph south = glyph(DeviceKind::Gamepad, GamepadFamily::Generic, "confirm");
  CHECK(south.face == FaceStyle::Positions);
  CHECK(south.symbol == "@south");
  CHECK(glyph(DeviceKind::Gamepad, GamepadFamily::Generic, "cancel").symbol == "@east");

  // Other buttons: a cap with the family's name of the button.
  const PromptGlyph start = glyph(DeviceKind::Gamepad, GamepadFamily::PlayStation, "pause");
  CHECK(start.kind == GlyphKind::Button);
  CHECK(start.symbol == "OPTIONS");
  // The pad's D-pad picks the battle's stances (docs/architecture/controls.md), so the menus'
  // up is the left stick.
  const PromptGlyph moveUp = glyph(DeviceKind::Gamepad, GamepadFamily::Xbox, "move_up");
  CHECK(moveUp.kind == GlyphKind::Stick);
  CHECK(moveUp.symbol == "LS");
  CHECK_FALSE(std::ranges::contains(promptClasses(moveUp), "glyph-press"));

  // A stick pushed in is not the stick tilted, and each family prints its own triggers.
  struct PadNames {
    GamepadFamily family;
    std::string_view press;
    std::string_view trigger;
  };
  for (const PadNames& pad :
       {PadNames{GamepadFamily::Xbox, "LS", "LT"}, PadNames{GamepadFamily::PlayStation, "L3", "L2"},
        PadNames{GamepadFamily::Nintendo, "LS", "ZL"}}) {
    const PromptGlyph pushed = glyph(DeviceKind::Gamepad, pad.family, "map_home");
    CHECK(pushed.symbol == pad.press);
    CHECK(std::ranges::contains(promptClasses(pushed), "glyph-press"));
    CHECK(glyph(DeviceKind::Gamepad, pad.family, "map_zoom_out").symbol == pad.trigger);
  }
  CHECK(glyph(DeviceKind::Gamepad, GamepadFamily::Xbox, "debug_console").kind == GlyphKind::None);
}

TEST_CASE("a cap shows the key as the player's keyboard prints it, and the pad's own marks") {
  input::ActionMap map;
  const auto keyCap = [&](const GameTexts& texts, KeyCode key) {
    map = input::ActionMap{};
    map.bind("confirm", input::KeyBinding{key});
    return promptGlyph(map, DeviceKind::KeyboardMouse, GamepadFamily::Xbox, "confirm",
                       *texts.catalog)
        .symbol;
  };
  const GameTexts german{"de"};
  CHECK(keyCap(german, input::keys::LeftCtrl) == "STRG");
  CHECK(keyCap(german, input::keys::Delete) == "ENTF");
  CHECK(keyCap(german, input::keys::LeftShift) == "@shift");
  const GameTexts japanese{"ja"};
  CHECK(keyCap(japanese, input::keys::LeftCtrl) == "CTRL");
  CHECK(keyCap(japanese, input::keys::Space) == "@space");

  const input::ActionMap defaults = input::defaultActionMap();
  CHECK(promptGlyph(defaults, DeviceKind::Gamepad, GamepadFamily::Xbox, "pause", *japanese.catalog)
            .symbol == "@menu");
}

TEST_CASE("every language draws every cap whole") {
  std::vector<KeyCode> keys;
  for (KeyCode key = 4; key <= 101; ++key) {
    if (!keyControl(key).empty()) {
      keys.push_back(key);
    }
  }
  for (KeyCode key = 224; key <= 230; ++key) {
    if (!keyControl(key).empty()) {
      keys.push_back(key);
    }
  }
  for (const std::string_view language : testlang::ShippedLanguages) {
    CAPTURE(language);
    const GameTexts texts{language};
    for (const KeyCode key : keys) {
      input::ActionMap map;
      map.bind("confirm", input::KeyBinding{key});
      const PromptGlyph glyph = promptGlyph(map, DeviceKind::KeyboardMouse, GamepadFamily::Xbox,
                                            "confirm", *texts.catalog);
      CAPTURE(glyph.control);
      CHECK(classicDraws(glyph.symbol));
    }
    for (const platform::MouseButton button :
         {platform::MouseButton::Left, platform::MouseButton::Right, platform::MouseButton::Middle,
          platform::MouseButton::Back, platform::MouseButton::Forward}) {
      input::ActionMap map;
      map.bind("confirm", input::MouseBinding{button});
      CHECK(classicDraws(promptGlyph(map, DeviceKind::KeyboardMouse, GamepadFamily::Xbox, "confirm",
                                     *texts.catalog)
                             .symbol));
    }
    for (const GamepadFamily family :
         {GamepadFamily::Xbox, GamepadFamily::PlayStation, GamepadFamily::Nintendo,
          GamepadFamily::Steam, GamepadFamily::Generic}) {
      for (std::size_t button = 0; button < platform::GamepadButtonCount; ++button) {
        input::ActionMap map;
        map.bind("confirm",
                 input::GamepadButtonBinding{static_cast<platform::GamepadButton>(button)});
        const PromptGlyph glyph =
            promptGlyph(map, DeviceKind::Gamepad, family, "confirm", *texts.catalog);
        CAPTURE(glyph.control);
        CHECK(classicDraws(glyph.symbol));
      }
    }
  }
}

TEST_CASE("a glyph follows rebinding") {
  const GameTexts english{"en"};
  const localization::Catalog& labels = *english.catalog;
  input::ActionMap map;
  map.bind("confirm", input::MouseBinding{platform::MouseButton::Left});
  map.bind("confirm", input::GamepadAxisBinding{.axis = platform::GamepadAxis::RightTrigger,
                                                .direction = 1.0F});
  const PromptGlyph mouse =
      promptGlyph(map, DeviceKind::KeyboardMouse, GamepadFamily::Xbox, "confirm", labels);
  CHECK(mouse.kind == GlyphKind::Mouse);
  CHECK(mouse.symbol == "@mouse_left");
  const PromptGlyph trigger =
      promptGlyph(map, DeviceKind::Gamepad, GamepadFamily::Xbox, "confirm", labels);
  CHECK(trigger.kind == GlyphKind::Stick);
  CHECK(trigger.symbol == "RT");
  map = input::ActionMap{};
  map.bind("confirm", input::KeyBinding{input::keys::E});
  map.bind("confirm", input::GamepadButtonBinding{platform::GamepadButton::East});
  CHECK(
      promptGlyph(map, DeviceKind::KeyboardMouse, GamepadFamily::Xbox, "confirm", labels).symbol ==
      "E");
  // The east button is now confirm: the circle on the original's pad.
  CHECK(
      promptGlyph(map, DeviceKind::Gamepad, GamepadFamily::PlayStation, "confirm", labels).shape ==
      "circle");
}

TEST_CASE("a glyph's classes and markup let each skin draw it") {
  const input::ActionMap map = input::defaultActionMap();
  const GameTexts english{"en"};
  const localization::Catalog& labels = *english.catalog;
  const PromptGlyph space =
      promptGlyph(map, DeviceKind::KeyboardMouse, GamepadFamily::Xbox, "confirm", labels);
  const PromptGlyph cross =
      promptGlyph(map, DeviceKind::Gamepad, GamepadFamily::PlayStation, "confirm", labels);

  CHECK(promptClasses(space) == std::vector<std::string>{"glyph", "glyph-key"});
  CHECK(promptClasses(cross) == std::vector<std::string>{"glyph", "glyph-face", "family-shapes",
                                                         "face-south", "shape-cross"});
  // The side a direction points at, on the arrow keys and on the pad's cross.
  const PromptGlyph arrow =
      promptGlyph(map, DeviceKind::KeyboardMouse, GamepadFamily::Xbox, "nav_left", labels);
  const PromptGlyph side =
      promptGlyph(map, DeviceKind::Gamepad, GamepadFamily::Xbox, "cross_up", labels);
  CHECK(promptClasses(arrow) ==
        std::vector<std::string>{"glyph", "glyph-key", "glyph-arrow", "glyph-arrow-left"});
  CHECK(promptClasses(side) ==
        std::vector<std::string>{"glyph", "glyph-button", "glyph-arrow", "glyph-arrow-up"});
  CHECK(isPromptClass("shape-cross"));
  CHECK(isPromptClass("glyph-key"));
  CHECK_FALSE(isPromptClass("key"));

  CHECK(promptMarkup(space, false) == R"(<span class="glyph-label">Space</span>)");
  // The classic icon: three drawings of a cap as wide as the space bar's symbol.
  const std::string icon = promptMarkup(space, true);
  CHECK(classicGlyphWidth(space) == 17);
  CHECK(contains(icon, "width: 51dp; decorator: image(/glyph/classic/cap/@space/0)"));
  CHECK(contains(icon, "frame-2"));
  // A shape: the original font's character and the drawn shape; its icon's drawings are the
  // skins' (the classic one has the original's own button).
  CHECK(promptMarkup(cross, false) ==
        R"(<span class="glyph-char">△</span><span class="glyph-art"></span>)");
  CHECK(contains(promptMarkup(cross, true), R"(<span class="glyph-frame frame-1"></span>)"));
  CHECK(promptMarkup(PromptGlyph{}, true).empty());
}

TEST_CASE("text markers and the original's button characters become the device's glyphs") {
  const input::ActionMap map = input::defaultActionMap();
  const GameTexts english{"en"};
  const localization::Catalog& labels = *english.catalog;
  DeviceKind device = DeviceKind::KeyboardMouse;
  GamepadFamily family = GamepadFamily::Xbox;
  const auto glyphOf = [&](std::string_view action) {
    return promptGlyph(map, device, family, action, labels);
  };

  CHECK(
      promptText("Press {prompt:confirm} <now>", false, glyphOf) ==
      R"(Press <span class="key glyph glyph-key"><span class="glyph-label">Space</span></span> &lt;now&gt;)");
  // A marker of an action with no control on this device shows nothing.
  CHECK(promptText("a{prompt:nothing}b", false, glyphOf) == "ab");
  // Our own texts keep their characters: "×" is a times sign there.
  CHECK(promptText("Meat ×3", false, glyphOf) == "Meat ×3");

  // The original's texts: the cross's cell ("△") is confirm, the triangle's ("×") the menu, and
  // the curling's "X button" too.
  const std::string slots = promptText("Use △ to match", true, glyphOf);
  CHECK(contains(slots, "Space"));
  CHECK_FALSE(contains(slots, "△"));
  CHECK(contains(promptText("with × you can", true, glyphOf), "Tab"));
  CHECK(contains(promptText("Press X button to throw it.", true, glyphOf),
                 R"(</span> to throw it.)"));

  // The same text follows the device in use.
  device = DeviceKind::Gamepad;
  CHECK(contains(promptText("Use △ to match", true, glyphOf), R"(glyph-label">A<)"));
  CHECK(promptText("a{prompt:debug_console}b", false, glyphOf) == "ab");
  family = GamepadFamily::PlayStation;
  const std::string shapes = promptText("Use △ to match, ○ to count", true, glyphOf);
  CHECK(contains(shapes, "shape-cross"));
  // The circle of the original's text is alt, the north button here.
  CHECK(contains(shapes, "shape-triangle"));
  family = GamepadFamily::Generic;
  CHECK(contains(promptText("{prompt:cancel}", false, glyphOf), "face-east"));
}

} // namespace dwe::ui
