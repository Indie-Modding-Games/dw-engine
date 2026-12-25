#include <InputActionIds.hpp>
#include <UiGlyphArt.hpp>
#include <UiPrompts.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::ui {
namespace {

// The original's texts that name a button, and the action the game binds that button to. The
// font draws the cross in the cell the extraction writes as "△" and the triangle in "×"; a
// corrected extraction ("✕") reads the same. The curling's help says "X button" in words.
struct OriginalButton {
  std::string_view text;
  std::string_view action;
};
constexpr std::array OriginalButtons{
    OriginalButton{.text = "X button", .action = input::actions::Confirm},
    OriginalButton{.text = "\xE2\x96\xB3",
                   .action = input::actions::Confirm}, // △, the cross's cell
    OriginalButton{.text = "\xE2\x9C\x95", .action = input::actions::Confirm}, // ✕
    OriginalButton{.text = "\xC3\x97", .action = input::actions::Menu},    // ×, the triangle's cell
    OriginalButton{.text = "\xE2\x97\x8B", .action = input::actions::Alt}, // ○
    OriginalButton{.text = "\xE2\x96\xA1", .action = input::actions::Extra}, // □
};

constexpr std::string_view MarkerOpen = "{prompt:";
constexpr char MarkerClose = '}';

std::string escapeRml(std::string_view text) {
  std::string out;
  out.reserve(text.size());
  for (const char c : text) {
    switch (c) {
    case '&':
      out += "&amp;";
      break;
    case '<':
      out += "&lt;";
      break;
    case '>':
      out += "&gt;";
      break;
    case '"':
      out += "&quot;";
      break;
    default:
      out += c;
    }
  }
  return out;
}

std::string_view kindName(GlyphKind kind) {
  switch (kind) {
  case GlyphKind::Key:
    return "key";
  case GlyphKind::Mouse:
    return "mouse";
  case GlyphKind::Face:
    return "face";
  case GlyphKind::Button:
    return "button";
  case GlyphKind::Stick:
    return "stick";
  case GlyphKind::None:
    break;
  }
  return "none";
}

std::string_view faceStyleName(FaceStyle style) {
  switch (style) {
  case FaceStyle::Shapes:
    return "shapes";
  case FaceStyle::Positions:
    return "positions";
  case FaceStyle::Letters:
    break;
  }
  return "letters";
}

constexpr std::array PromptClassPrefixes{std::string_view{"glyph"}, std::string_view{"family-"},
                                         std::string_view{"face-"}, std::string_view{"shape-"}};

// The way a direction key or a cross's side points, or nothing for any other control.
std::string_view arrowOf(const PromptGlyph& glyph) {
  std::string_view way = glyph.symbol;
  for (const std::string_view prefix : {std::string_view{"@"}, std::string_view{"dpad_"}}) {
    if (way.starts_with(prefix)) {
      way.remove_prefix(prefix.size());
    }
  }
  constexpr std::array Ways{std::string_view{"up"}, std::string_view{"down"},
                            std::string_view{"left"}, std::string_view{"right"}};
  return glyph.symbol.starts_with('@') && std::ranges::contains(Ways, way) ? way
                                                                           : std::string_view{};
}

// The drawing's path (glyph_art.hpp): a round button for a face button, a cap for anything else.
std::string classicArtSource(const PromptGlyph& glyph, int frame) {
  const std::string_view base = glyph.kind == GlyphKind::Face ? "button" : "cap";
  return std::format("/glyph/classic/{}/{}/{}", base, glyph.symbol, frame);
}

// A `{prompt:action}` marker at the start of a text: the action it names and its length.
struct PromptMarker {
  std::string_view action;
  std::size_t length = 0;
};

std::optional<PromptMarker> markerAt(std::string_view text) {
  if (!text.starts_with(MarkerOpen)) {
    return std::nullopt;
  }
  const std::size_t close = text.find(MarkerClose);
  if (close == std::string_view::npos) {
    return std::nullopt;
  }
  return PromptMarker{.action = text.substr(MarkerOpen.size(), close - MarkerOpen.size()),
                      .length = close + 1};
}

// The original's name of a button at the start of a text, if any.
const OriginalButton* originalButtonAt(std::string_view text) {
  const auto named = std::ranges::find_if(
      OriginalButtons, [text](const OriginalButton& b) { return text.starts_with(b.text); });
  return named != OriginalButtons.end() ? &*named : nullptr;
}

// A prompt text as it is written: its markup so far and the plain text not yet escaped.
class PromptWriter {
public:
  void addPlain(char c) { plain_ += c; }

  void flush() {
    out_ += escapeRml(plain_);
    plain_.clear();
  }

  // A marker's glyph: nothing when the action has no control.
  void addGlyph(const PromptGlyph& glyph) {
    if (glyph.kind != GlyphKind::None) {
      out_ += promptSpan(glyph);
    }
  }

  // An original button's name: its glyph, or the name itself when the action has no control.
  void addButton(const PromptGlyph& glyph, std::string_view name) {
    if (glyph.kind == GlyphKind::None) {
      plain_ += name;
      return;
    }
    flush();
    out_ += promptSpan(glyph);
  }

  [[nodiscard]] std::string take() { return std::move(out_); }

private:
  std::string out_;
  std::string plain_;
};

} // namespace

std::vector<std::string> promptClasses(const PromptGlyph& glyph) {
  std::vector<std::string> classes{"glyph", std::format("glyph-{}", kindName(glyph.kind))};
  if (const std::string_view way = arrowOf(glyph); !way.empty()) {
    classes.emplace_back("glyph-arrow");
    classes.push_back(std::format("glyph-arrow-{}", way));
  }
  if (glyph.control.ends_with("_stick_click")) {
    classes.emplace_back("glyph-press");
  }
  if (glyph.kind == GlyphKind::Face) {
    classes.push_back(std::format("family-{}", faceStyleName(glyph.face)));
    classes.push_back(std::format("face-{}", glyph.position));
    if (glyph.touch) {
      classes.emplace_back("family-touch");
    }
    if (!glyph.shape.empty()) {
      classes.push_back(std::format("shape-{}", glyph.shape));
    }
  }
  return classes;
}

bool isPromptClass(std::string_view name) {
  return std::ranges::any_of(PromptClassPrefixes,
                             [name](std::string_view prefix) { return name.starts_with(prefix); });
}

int classicGlyphWidth(const PromptGlyph& glyph) {
  if (glyph.kind == GlyphKind::None) {
    return 0;
  }
  return glyph.kind == GlyphKind::Face ? 16 : classicCapWidth(glyph.symbol);
}

std::string promptMarkup(const PromptGlyph& glyph, bool icon, std::string_view id) {
  std::string markup;
  if (glyph.kind == GlyphKind::None) {
    return markup;
  }
  if (glyph.kind == GlyphKind::Face && glyph.face == FaceStyle::Shapes) {
    markup = std::format(R"(<span class="glyph-char">{}</span><span class="glyph-art"></span>)",
                         originalShapeCharacter(glyph.shape));
  } else if (glyph.kind == GlyphKind::Face && glyph.face == FaceStyle::Positions) {
    markup = R"(<span class="glyph-art"></span>)";
  } else {
    markup = std::format(R"(<span class="glyph-label">{}</span>)", escapeRml(glyph.label));
  }
  if (icon) {
    // The shapes' drawings come from the skins' style sheets: the classic one has the original's
    // own button for the cross.
    const bool styled = glyph.kind == GlyphKind::Face && glyph.face == FaceStyle::Shapes;
    const int width = classicGlyphWidth(glyph) * 3;
    for (int frame = 0; frame < 3; ++frame) {
      const std::string frameId =
          id.empty() ? std::string{} : std::format(R"( id="{}-frame-{}")", escapeRml(id), frame);
      if (styled) {
        markup += std::format(R"(<span class="glyph-frame frame-{}"{}></span>)", frame, frameId);
      } else {
        markup += std::format(
            R"(<span class="glyph-frame frame-{}"{} style="width: {}dp; decorator: image({});"></span>)",
            frame, frameId, width, classicArtSource(glyph, frame));
      }
    }
  }
  return markup;
}

std::string promptSpan(const PromptGlyph& glyph) {
  std::string classes = "key";
  for (const std::string& name : promptClasses(glyph)) {
    classes += ' ';
    classes += name;
  }
  return std::format(R"(<span class="{}">{}</span>)", classes, promptMarkup(glyph, false));
}

std::string promptText(std::string_view text, bool originalButtons,
                       const std::function<PromptGlyph(std::string_view)>& glyphOf) {
  PromptWriter writer;
  while (!text.empty()) {
    if (const std::optional<PromptMarker> marker = markerAt(text)) {
      writer.flush();
      writer.addGlyph(glyphOf(marker->action));
      text.remove_prefix(marker->length);
      continue;
    }
    if (const OriginalButton* named = originalButtons ? originalButtonAt(text) : nullptr) {
      writer.addButton(glyphOf(named->action), named->text);
      text.remove_prefix(named->text.size());
      continue;
    }
    writer.addPlain(text.front());
    text.remove_prefix(1);
  }
  writer.flush();
  return writer.take();
}

} // namespace dwe::ui
