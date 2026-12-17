#include "story_text_rows.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <format>
#include <system_error>
#include <utility>
#include <variant>

namespace dwe::app {

namespace {

constexpr std::string_view TextboxPrefix = "story_textbox";
constexpr std::string_view TextboxRowList = "story_textbox.row";

// The rows and coloured runs the document has room for: the tallest sized box on the disc has 10
// rows, and a row changes colour a few times at most.
constexpr std::size_t MaxRows = 12;
constexpr std::size_t MaxRuns = 8;

// The font's colours: a {color:N} tag of the original's text becomes a marker the runs split at
// (formatText fills a placeholder from an argument of its name before it drops the tag).
constexpr char ColorMarker = '\x1F';
constexpr std::array<std::string_view, 16> ColorTags{
    "color:0", "color:1", "color:2",  "color:3",  "color:4",  "color:5",  "color:6",  "color:7",
    "color:8", "color:9", "color:10", "color:11", "color:12", "color:13", "color:14", "color:15"};

// A cell whose first byte is 0 ends the page's drawing: script_textbox.c drawString2 stops at the
// byte 0 and drawTextboxStrings draws no more rows, while showTextbox still counts the rows after
// it (apps/docs/formats/texts.md). The US text has a few, before the leftovers of a longer line.
// dwx writes it {stop} ({stop:raw=XX}); content extracted before ExtractorVersion 11 has
// {cell:00XX}.
constexpr std::array<std::string_view, 3> EndingTagPrefixes{"{stop}", "{stop:", "{cell:00"};
constexpr char TagClose = '}';

bool endsDrawing(std::string_view text) {
  return std::ranges::any_of(
             EndingTagPrefixes,
             [text](std::string_view prefix) { return text.starts_with(prefix); }) &&
         text.find(TagClose) != std::string_view::npos;
}

// Whether a name ending at `at` runs into a word: the next character past the colour markers is a
// letter or a digit (an ASCII one, or a UTF-8 lead byte of a Latin letter: U+00C0 on; U+00A1 and
// U+00BF, the Spanish opening marks, are not).
bool wordFollows(std::string_view text, std::size_t at) {
  constexpr unsigned char FirstLatinLetterLead = 0xC3;
  while (at < text.size() && text[at] == ColorMarker) {
    const std::size_t end = text.find(ColorMarker, at + 1);
    if (end == std::string_view::npos) {
      return false;
    }
    at = end + 1;
  }
  if (at >= text.size()) {
    return false;
  }
  const auto c = static_cast<unsigned char>(text[at]);
  return std::isalnum(c) != 0 || c >= FirstLatinLetterLead;
}

} // namespace

std::string endedName(std::string_view name) {
  std::string ended{name};
  ended += NameEnd;
  return ended;
}

bool spacesAfterNames(const ui::UiFrame& ui) {
  const ui::UiValue value = ui.setting(NameSpacingSetting);
  const bool* on = std::get_if<bool>(&value);
  return on == nullptr || *on;
}

std::vector<localization::TextArgument> colorArguments() {
  std::vector<localization::TextArgument> colors;
  colors.reserve(ColorTags.size());
  for (std::size_t color = 0; color < ColorTags.size(); ++color) {
    colors.push_back({.name = ColorTags.at(color),
                      .value = std::format("{}{}{}", ColorMarker, color, ColorMarker)});
  }
  return colors;
}

void appendPageRows(std::vector<TextRow>& rows, std::string_view text, bool spaceAfterNames) {
  std::int64_t color = PageColor;
  TextRow row;
  std::string run;
  auto endRun = [&] {
    if (!run.empty() && row.size() < MaxRuns) {
      row.push_back({.text = std::move(run), .color = color});
    } else if (!run.empty()) {
      row.back().text += run;
    }
    run.clear();
  };
  bool ended = false;
  for (std::size_t at = 0; at < text.size(); ++at) {
    const char c = text[at];
    if (c == '\n') {
      endRun();
      rows.push_back(std::move(row));
      row.clear();
    } else if (ended) {
      continue;
    } else if (endsDrawing(text.substr(at))) {
      endRun();
      ended = true;
    } else if (c == NameEnd) {
      if (spaceAfterNames && wordFollows(text, at + 1)) {
        run += ' ';
      }
    } else if (c == ColorMarker) {
      endRun();
      const std::size_t end = text.find(ColorMarker, at + 1);
      if (std::from_chars(text.data() + at + 1, text.data() + end, color).ec != std::errc{}) {
        color = PageColor;
      }
      at = end;
    } else {
      run += c;
    }
  }
  endRun();
  rows.push_back(std::move(row));
  if (rows.size() > MaxRows) {
    rows.resize(MaxRows);
  }
}

std::size_t longestRow(const std::vector<TextRow>& rows, std::size_t first) {
  std::size_t longest = 0;
  for (std::size_t row = first; row < rows.size(); ++row) {
    std::size_t characters = 0;
    for (const TextRun& run : rows[row]) {
      // UTF-8: every byte but a continuation byte starts a code point.
      characters += static_cast<std::size_t>(std::ranges::count_if(
          run.text, [](char byte) { return (static_cast<unsigned char>(byte) & 0xC0U) != 0x80U; }));
    }
    longest = std::max(longest, characters);
  }
  return longest;
}

screens::ScreenSettings textboxSettings(const TextboxLook& look, const std::vector<TextRow>& rows) {
  screens::ScreenSettings settings{
      {.name = std::format("{}.open", TextboxPrefix), .value = look.open},
      {.name = std::format("{}.kind", TextboxPrefix),
       .value = std::string{look.speech ? "speech" : "sized"}},
      {.name = std::format("{}.columns", TextboxPrefix),
       .value = static_cast<double>(look.columns)},
      {.name = std::format("{}.rows", TextboxPrefix), .value = static_cast<double>(look.rows)},
      {.name = std::format("{}.opening", TextboxPrefix), .value = look.opening},
      {.name = std::format("{}.origin_x", TextboxPrefix),
       .value = look.origin ? static_cast<double>(look.origin->x) : -1.0},
      {.name = std::format("{}.origin_y", TextboxPrefix),
       .value = look.origin ? static_cast<double>(look.origin->y) : -1.0},
      {.name = std::format("{}.prompt", TextboxPrefix), .value = look.prompt},
      {.name = std::format("{}.cursor_row", TextboxPrefix),
       .value = look.cursorRow ? static_cast<double>(*look.cursorRow) : -1.0},
      {.name = std::format("{}.cursor_columns", TextboxPrefix),
       .value = look.cursorColumns ? static_cast<double>(*look.cursorColumns) : -1.0},
      {.name = std::format("{}.row_count", TextboxPrefix),
       .value = static_cast<double>(rows.size())},
      {.name = std::format("{}.top", TextboxPrefix), .value = look.top},
      {.name = std::format("{}.speaker", TextboxPrefix), .value = look.speaker},
      {.name = std::format("{}.speaker_kind", TextboxPrefix),
       .value = std::string{look.speakerKind}},
      {.name = std::format("{}.options", TextboxPrefix),
       .value = static_cast<double>(look.options)},
      {.name = std::format("{}.first_option", TextboxPrefix),
       .value = static_cast<double>(look.firstOption)},
  };
  for (std::size_t row = 0; row < rows.size(); ++row) {
    settings.push_back({.name = screens::listEntryName(TextboxRowList, row, "runs"),
                        .value = static_cast<double>(rows[row].size())});
    const std::string runs = std::format("{}.{}.run", TextboxRowList, row);
    for (std::size_t run = 0; run < rows[row].size(); ++run) {
      settings.push_back(
          {.name = screens::listEntryName(runs, run, "text"), .value = rows[row][run].text});
      settings.push_back({.name = screens::listEntryName(runs, run, "color"),
                          .value = static_cast<double>(rows[row][run].color)});
    }
  }
  return settings;
}

bool rectHolds(const ui::Ui::Rect& rect, glm::vec2 point) {
  return rect.right > rect.left && rect.bottom > rect.top && point.x >= rect.left &&
         point.x < rect.right && point.y >= rect.top && point.y < rect.bottom;
}

OptionPointer optionPointer(const ui::Ui& ui, const input::InputState& input, std::size_t first) {
  const bool moved = input.pointerMoved();
  const bool clicked = input.wasClicked("confirm");
  const auto pointer = input.pointer();
  if ((!moved && !clicked) || !pointer || !ui.isVisible(StoryTextboxDocument)) {
    return {};
  }
  const glm::vec2 point{pointer->x, pointer->y};
  for (std::size_t row = first; row < MaxRows; ++row) {
    // The rows as drawn: a box drawn smaller to fit the window moves them.
    const auto rect = ui.elementDrawnRect(StoryTextboxDocument, std::format("row-{}", row));
    if (rect && rectHolds(*rect, point)) {
      const std::size_t option = row - first;
      return {.pointed = moved ? std::optional{option} : std::nullopt,
              .clicked = clicked ? std::optional{option} : std::nullopt};
    }
  }
  return {};
}

} // namespace dwe::app
