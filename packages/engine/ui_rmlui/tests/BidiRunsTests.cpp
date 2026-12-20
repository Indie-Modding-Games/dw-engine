#include <doctest/doctest.h>

#include <string>
#include <string_view>
#include <vector>

#include "fonts/BidiRuns.hpp"

namespace dwe::ui {
namespace {

using Rml::Style::Direction;

struct BidiRun {
  std::string text;
  bool rightToLeft;
  bool operator==(const BidiRun&) const = default;
};

std::vector<BidiRun> runsOf(std::string_view line, Direction direction) {
  std::vector<BidiRun> runs;
  for (const VisualRun& run :
       visualRuns(Rml::StringView{line.data(), line.data() + line.size()}, direction)) {
    runs.push_back(
        {.text = std::string{run.text.begin(), run.text.end()}, .rightToLeft = run.rightToLeft});
  }
  return runs;
}

Rml::StringView viewOf(std::string_view text) {
  return {text.data(), text.data() + text.size()};
}

} // namespace

TEST_CASE("a Latin line needs no bidi unless its paragraph runs right to left") {
  CHECK_FALSE(needsBidi(viewOf("Hello 12"), Direction::Ltr));
  CHECK_FALSE(needsBidi(viewOf("Hello"), Direction::Auto));
  CHECK(needsBidi(viewOf("Hello"), Direction::Rtl));
  CHECK(needsBidi(viewOf("Go مرحبا"), Direction::Ltr));
}

TEST_CASE("numbers and Latin words inside Arabic stay left-to-right runs") {
  const std::vector<BidiRun> runs = runsOf("عندك 12 قطعة", Direction::Rtl);
  REQUIRE(runs.size() == 3);
  // Shown from the left: the last Arabic word, the number, the first word.
  CHECK(runs[0] == BidiRun{.text = " قطعة", .rightToLeft = true});
  CHECK(runs[1] == BidiRun{.text = "12", .rightToLeft = false});
  CHECK(runs[2] == BidiRun{.text = "عندك ", .rightToLeft = true});
}

TEST_CASE("an Arabic word in a left-to-right line is one right-to-left run") {
  const std::vector<BidiRun> runs = runsOf("Name: سامي", Direction::Ltr);
  REQUIRE(runs.size() == 2);
  CHECK(runs[0] == BidiRun{.text = "Name: ", .rightToLeft = false});
  CHECK(runs[1] == BidiRun{.text = "سامي", .rightToLeft = true});
}

TEST_CASE("an automatic direction follows the first strong letter") {
  CHECK(runsOf("مرحبا", Direction::Auto) ==
        std::vector<BidiRun>{{.text = "مرحبا", .rightToLeft = true}});
  CHECK(runsOf("abc", Direction::Auto) ==
        std::vector<BidiRun>{{.text = "abc", .rightToLeft = false}});
  CHECK(runsOf("", Direction::Rtl).empty());
}

TEST_CASE("the right-to-left languages") {
  CHECK(isRightToLeftLanguage("ar"));
  CHECK(isRightToLeftLanguage("ar_EG"));
  CHECK(isRightToLeftLanguage("he"));
  CHECK_FALSE(isRightToLeftLanguage("en"));
  CHECK_FALSE(isRightToLeftLanguage("th"));
  CHECK_FALSE(isRightToLeftLanguage("tr"));
}

TEST_CASE("reversing keeps each character's bytes together") {
  CHECK(reversedCharacters("abc") == "cba");
  CHECK(reversedCharacters("aé字") == "字éa");
  CHECK(reversedCharacters("").empty());
}

} // namespace dwe::ui
