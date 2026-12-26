#pragma once

#include <FaceStyle.hpp>

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::ui {

// --- Glyphs: a prompt drawn as the control itself (apps/docs/architecture/ui.md, «Button glyphs»).

// What a prompt's glyph draws: a key cap, a mouse button, one of the four face buttons, another
// gamepad button (Start, a shoulder, the d-pad), or a stick or trigger. None when nothing on the
// device in use triggers the action.
enum class GlyphKind : std::uint8_t { None, Key, Mouse, Face, Button, Stick };

using FaceStyle = input::gamepad::FaceStyle;

struct PromptGlyph {
  GlyphKind kind = GlyphKind::None;
  // The control (promptControl) and its label in the player's language (controlLabel).
  std::string control;
  std::string label;
  // For a face button: its family's style, its position ("south", "east", "west", "north") and,
  // in the shapes style, its shape ("cross", "circle", "square", "triangle").
  FaceStyle face = FaceStyle::Letters;
  std::string position;
  std::string shape;
  // A face button of the touch controls: it shows the picture of the touch button (ui/touch/icon_*)
  // in place of a letter or position, through the class family-touch.
  bool touch = false;
  // What the drawn glyph (glyph_art.hpp) shows on its button or cap: a named symbol ("@space",
  // "@enter", "@cross", "@south", "@dpad_up") or a short text in capitals ("A", "ESC", "F10",
  // "LMB" for the left mouse button).
  std::string symbol;
};

// The classes a prompt's element takes for its glyph, so a skin styles each kind its own way:
// "glyph", "glyph-key" (or -mouse, -face, -button, -stick, -none) and for a face button
// "family-letters" (or -shapes, -positions), "face-south" and "shape-cross". A direction key and a
// side of the cross add "glyph-arrow" and "glyph-arrow-up" (or -down, -left, -right), and a stick
// pushed in, not tilted, "glyph-press".
[[nodiscard]] std::vector<std::string> promptClasses(const PromptGlyph& glyph);

// Whether a class is one promptClasses gives, to take the last glyph's off an element.
[[nodiscard]] bool isPromptClass(std::string_view name);

// The RML inside a prompt's element: the label (.glyph-label), or for a shape the original font's
// character (.glyph-char, for a skin that keeps that font) and the drawn shape (.glyph-art), or for
// a position the drawn position. An icon (the classic box's animated confirm button) also carries
// the three drawings of its animation (.glyph-frame.frame-0 to -2), with the ids <id>-frame-0 to -2
// when the element has an id.
[[nodiscard]] std::string promptMarkup(const PromptGlyph& glyph, bool icon,
                                       std::string_view id = {});

// A whole glyph inside a text: a span with the classes, the "key" class of the button prompts and
// the markup.
[[nodiscard]] std::string promptSpan(const PromptGlyph& glyph);

// The drawn glyph's size in the classic skin: its width in the original's pixels (a round button
// is 16, a cap grows with its text); every drawing is 12 tall. Zero for no glyph.
[[nodiscard]] int classicGlyphWidth(const PromptGlyph& glyph);
inline constexpr int ClassicGlyphHeight = 12;

// A text with the active device's glyphs in it, as RML: every {prompt:<action>} marker becomes the
// glyph of that action, the rest is escaped text. With `originalButtons` (a text of the original
// game), the original font's button characters and its words "X button" are markers too: the cross
// is `confirm`, the triangle `menu` (the original's game menu and its cancel), the circle `alt` and
// the square `extra`, the buttons the game binds them to. A character whose action has no control
// on the device stays as written; such a marker shows nothing.
[[nodiscard]] std::string promptText(std::string_view text, bool originalButtons,
                                     const std::function<PromptGlyph(std::string_view)>& glyphOf);

// The characters the original's font draws its pad's shapes with: the extracted texts write the
// cross's cell as "△" and the triangle's as "×" (font/main_meta.yaml, cells 77 and 78).
[[nodiscard]] std::string_view originalShapeCharacter(std::string_view shape);

} // namespace dwe::ui
