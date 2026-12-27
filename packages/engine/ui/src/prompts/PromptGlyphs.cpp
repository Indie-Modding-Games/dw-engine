#include <ControlName.hpp>
#include <GamepadFamilies.hpp>
#include <UiPrompts.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace dwe::ui {
namespace {

using input::GamepadPrefix;
using input::KeyPrefix;
using input::MousePrefix;
using platform::GamepadFamily;

// The shapes of the four face buttons by position, as the original's pad marks them.
struct FaceShape {
  std::string_view position;
  std::string_view shape;
  std::string_view character; // the original font's (originalShapeCharacter)
};
constexpr std::array FaceShapes{
    FaceShape{.position = "south", .shape = "cross", .character = "\xE2\x96\xB3"}, // △
    FaceShape{.position = "east", .shape = "circle", .character = "\xE2\x97\x8B"}, // ○
    FaceShape{.position = "west", .shape = "square", .character = "\xE2\x96\xA1"}, // □
    FaceShape{.position = "north", .shape = "triangle", .character = "\xC3\x97"},  // ×
};

// The keys whose cap shows a drawn symbol, the same in every language.
struct KeySymbol {
  std::string_view key;
  std::string_view symbol;
};
constexpr std::array KeySymbols{
    KeySymbol{.key = "space", .symbol = "@space"},
    KeySymbol{.key = "enter", .symbol = "@enter"},
    KeySymbol{.key = "keypad_enter", .symbol = "@enter"},
    KeySymbol{.key = "backspace", .symbol = "@backspace"},
    KeySymbol{.key = "up", .symbol = "@up"},
    KeySymbol{.key = "down", .symbol = "@down"},
    KeySymbol{.key = "left", .symbol = "@left"},
    KeySymbol{.key = "right", .symbol = "@right"},
    KeySymbol{.key = "minus", .symbol = "-"},
    KeySymbol{.key = "equals", .symbol = "="},
    KeySymbol{.key = "comma", .symbol = ","},
    KeySymbol{.key = "period", .symbol = "."},
    KeySymbol{.key = "slash", .symbol = "@slash"},
    KeySymbol{.key = "left_bracket", .symbol = "@left_bracket"},
    KeySymbol{.key = "right_bracket", .symbol = "@right_bracket"},
    KeySymbol{.key = "backslash", .symbol = "@backslash"},
    KeySymbol{.key = "semicolon", .symbol = "@semicolon"},
    KeySymbol{.key = "apostrophe", .symbol = "@apostrophe"},
    KeySymbol{.key = "grave", .symbol = "@grave"},
    KeySymbol{.key = "angle_bracket", .symbol = "@angle_bracket"},
    KeySymbol{.key = "print_screen", .symbol = "PRTSC"},
    KeySymbol{.key = "scroll_lock", .symbol = "SCRLK"},
    KeySymbol{.key = "pause", .symbol = "PAUSE"},
    KeySymbol{.key = "num_lock", .symbol = "NUMLK"},
    KeySymbol{.key = "context_menu", .symbol = "MENU"},
    KeySymbol{.key = "keypad_multiply", .symbol = "NUMX"},
    KeySymbol{.key = "keypad_divide", .symbol = "NUMDIV"},
    KeySymbol{.key = "keypad_period", .symbol = "NUMDEL"},
    KeySymbol{.key = "keypad_plus", .symbol = "NUM+"},
    KeySymbol{.key = "keypad_minus", .symbol = "NUM-"},
};

// The keys whose cap shows the short name printed on the player's keyboard, from the texts
// (prompt.cap.<cap>): Strg on a German one where an English one says Ctrl.
struct KeyCap {
  std::string_view key;
  std::string_view cap;
};
constexpr std::array KeyCaps{
    KeyCap{.key = "escape", .cap = "escape"},       KeyCap{.key = "tab", .cap = "tab"},
    KeyCap{.key = "delete", .cap = "delete"},       KeyCap{.key = "insert", .cap = "insert"},
    KeyCap{.key = "home", .cap = "home"},           KeyCap{.key = "end", .cap = "end"},
    KeyCap{.key = "page_up", .cap = "page_up"},     KeyCap{.key = "page_down", .cap = "page_down"},
    KeyCap{.key = "caps_lock", .cap = "caps_lock"}, KeyCap{.key = "shift", .cap = "shift"},
    KeyCap{.key = "left_shift", .cap = "shift"},    KeyCap{.key = "right_shift", .cap = "shift"},
    KeyCap{.key = "ctrl", .cap = "ctrl"},           KeyCap{.key = "left_ctrl", .cap = "ctrl"},
    KeyCap{.key = "right_ctrl", .cap = "ctrl"},     KeyCap{.key = "alt", .cap = "alt"},
    KeyCap{.key = "left_alt", .cap = "alt"},        KeyCap{.key = "right_alt", .cap = "alt_gr"},
};
constexpr std::string_view CapKeyPrefix = "prompt.cap.";

// The longest text a cap draws: a longer label is cut (the drawing's font is the glyphs' own).
constexpr std::size_t MaxSymbolText = 7;

// A label in the capitals the drawn glyphs' font has (A-Z, 0-9, + and -), cut to MaxSymbolText.
std::string symbolText(std::string_view label) {
  std::string text;
  for (const char c : label) {
    const auto u = static_cast<unsigned char>(c);
    if (std::isalnum(u) != 0 && u < 0x80) {
      text += static_cast<char>(std::toupper(u));
    } else if (c == '+' || c == '-') {
      text += c;
    }
    if (text.size() == MaxSymbolText) {
      break;
    }
  }
  return text.empty() ? std::string{"?"} : text;
}

std::string keySymbol(std::string_view key, std::string_view label,
                      const localization::Catalog& texts) {
  for (const KeySymbol& named : KeySymbols) {
    if (named.key == key) {
      return std::string{named.symbol};
    }
  }
  for (const KeyCap& named : KeyCaps) {
    if (named.key != key) {
      continue;
    }
    if (auto found = texts.find(std::format("{}{}", CapKeyPrefix, named.cap))) {
      const std::string cap = localization::formatText(*found, {});
      return cap.starts_with('@') ? cap : symbolText(cap);
    }
    break;
  }
  constexpr std::string_view Keypad = "keypad_";
  if (key.starts_with(Keypad)) {
    return std::format("NUM{}", symbolText(key.substr(Keypad.size())));
  }
  return symbolText(label);
}

// What the family prints on a button (input::gamepad::FamilyTable), or the fallback.
std::string printedSymbol(GamepadFamily family, std::string_view button, std::string fallback) {
  const auto padButton = input::gamepadButtonNamed(button);
  const auto printed = padButton ? input::gamepad::buttonSymbol(family, *padButton) : std::nullopt;
  return printed ? std::string{*printed} : std::move(fallback);
}

std::string padSymbol(GamepadFamily family, std::string_view button, std::string_view label) {
  if (button == "guide") {
    return "@home";
  }
  if (button == "left_stick_click" || button == "right_stick_click") {
    const char side = button.starts_with("left") ? 'L' : 'R';
    return std::format("{}{}", side, input::gamepad::familyInfo(family).stickClickMark);
  }
  return printedSymbol(family, button, symbolText(label));
}

// A stick reads the same on every pad; a trigger, as its family prints it.
std::string axisSymbol(GamepadFamily family, std::string_view axis) {
  const bool left = axis.starts_with("left");
  if (axis.ends_with("_stick")) {
    return left ? "LS" : "RS";
  }
  const input::gamepad::FamilyInfo& info = input::gamepad::familyInfo(family);
  return std::string{left ? info.leftTrigger : info.rightTrigger};
}

} // namespace

FaceStyle faceStyleOf(GamepadFamily family) {
  return input::gamepad::familyInfo(family).faceStyle;
}

std::string_view originalShapeCharacter(std::string_view shape) {
  for (const FaceShape& face : FaceShapes) {
    if (face.shape == shape) {
      return face.character;
    }
  }
  return {};
}

PromptGlyph promptGlyph(const input::ActionMap& map, input::DeviceKind device, GamepadFamily family,
                        std::string_view action, const localization::Catalog& texts) {
  PromptGlyph glyph;
  glyph.control = promptControl(map, device, action);
  if (glyph.control.empty()) {
    return glyph;
  }
  glyph.label = controlLabel(glyph.control, family, texts);
  if (glyph.control.starts_with(KeyPrefix)) {
    glyph.kind = GlyphKind::Key;
    glyph.symbol =
        keySymbol(std::string_view{glyph.control}.substr(KeyPrefix.size()), glyph.label, texts);
    return glyph;
  }
  if (glyph.control.starts_with(MousePrefix)) {
    glyph.kind = GlyphKind::Mouse;
    const std::string_view button = std::string_view{glyph.control}.substr(MousePrefix.size());
    glyph.symbol = button == "left"     ? "@mouse_left"
                   : button == "right"  ? "@mouse_right"
                   : button == "middle" ? "@mouse_middle"
                   : button == "back"   ? "M4"
                                        : "M5";
    return glyph;
  }
  const std::string_view button = std::string_view{glyph.control}.substr(GamepadPrefix.size());
  const auto face = std::ranges::find(FaceShapes, button, &FaceShape::position);
  if (face != FaceShapes.end()) {
    glyph.kind = GlyphKind::Face;
    glyph.face = faceStyleOf(family);
    glyph.touch = family == GamepadFamily::Touch;
    glyph.position = std::string{face->position};
    switch (glyph.face) {
    case FaceStyle::Shapes:
      glyph.shape = std::string{face->shape};
      glyph.symbol = std::format("@{}", face->shape);
      break;
    case FaceStyle::Positions:
      glyph.symbol = printedSymbol(family, button, std::format("@{}", face->position));
      break;
    case FaceStyle::Letters:
      glyph.symbol = symbolText(glyph.label);
      break;
    }
    return glyph;
  }
  if (button.starts_with("dpad_")) {
    glyph.kind = GlyphKind::Button;
    glyph.symbol = std::format("@{}", button);
    return glyph;
  }
  if (button.ends_with("_stick") || button.ends_with("_trigger")) {
    glyph.kind = GlyphKind::Stick;
    glyph.symbol = axisSymbol(family, button);
    return glyph;
  }
  glyph.kind = GlyphKind::Button;
  glyph.symbol = padSymbol(family, button, glyph.label);
  return glyph;
}

} // namespace dwe::ui
