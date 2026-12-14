#pragma once

#include <RmlUi/Core/StringUtilities.h>
#include <RmlUi/Core/StyleTypes.h>
#include <RmlUi/Core/Types.h>

#include <string>
#include <string_view>
#include <vector>

namespace dwe::ui {

// A stretch of a line in one direction, in the order the line shows them from the left.
struct VisualRun {
  Rml::StringView text;
  bool rightToLeft = false;
};

// True when a line needs the bidirectional algorithm: it has right-to-left letters or its paragraph
// runs right to left.
[[nodiscard]] bool needsBidi(Rml::StringView line, Rml::Style::Direction direction);

// The runs of a line in visual order (Unicode's bidirectional algorithm, SheenBidi): numbers and
// Latin words inside Arabic stay left to right. An automatic direction takes the line's first
// strong letter's.
[[nodiscard]] std::vector<VisualRun> visualRuns(Rml::StringView line,
                                                Rml::Style::Direction direction);

// The languages written right to left: their documents get dir="rtl".
[[nodiscard]] bool isRightToLeftLanguage(std::string_view language);

// The characters of a UTF-8 text in reverse order.
[[nodiscard]] std::string reversedCharacters(std::string_view text);

} // namespace dwe::ui
