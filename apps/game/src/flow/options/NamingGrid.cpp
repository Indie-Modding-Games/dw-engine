#include "flow/options/NamingGrid.hpp"

#include <algorithm>
#include <format>
#include <utility>

#include "hangul_input.hpp"
#include "story_text_rows.hpp"

namespace dwe::app {
namespace {

constexpr std::string_view Prefix = "naming_box";
// A space is an empty cell: it is no letter to start a name with (tickNamingBox: 0x8140 first).
constexpr std::string_view Blank = " ";
constexpr unsigned char ContinuationMask = 0xC0U;
constexpr unsigned char ContinuationBits = 0x80U;
constexpr std::string_view PagePreviousId = "page-previous";
constexpr std::string_view PageNextId = "page-next";

bool isEastAsian(std::string_view letter) {
  if (letter.size() != 3) {
    return false; // every one of them takes three bytes of UTF-8
  }
  const auto byte = [&](std::size_t at) {
    return static_cast<char32_t>(static_cast<unsigned char>(letter[at]));
  };
  const char32_t c = ((byte(0) & 0x0FU) << 12U) | ((byte(1) & 0x3FU) << 6U) | (byte(2) & 0x3FU);
  return (c >= 0x3000U && c <= 0x30FFU) || (c >= 0x3130U && c <= 0x318FU) ||
         (c >= 0x3400U && c <= 0x4DBFU) || (c >= 0x4E00U && c <= 0x9FFFU) ||
         (c >= 0xAC00U && c <= 0xD7A3U) || (c >= 0xF900U && c <= 0xFAFFU);
}

bool rowsHave(const std::vector<std::string>& rows, std::string_view letter) {
  return std::ranges::any_of(rows, [&](const std::string& row) {
    return std::ranges::contains(namingLettersOf(row), letter);
  });
}

} // namespace

std::vector<std::string> namingLettersOf(std::string_view text) {
  std::vector<std::string> letters;
  for (const char c : text) {
    const auto byte = static_cast<unsigned char>(c);
    if ((byte & ContinuationMask) == ContinuationBits && !letters.empty()) {
      letters.back() += c;
    } else {
      letters.emplace_back(1, c);
    }
  }
  return letters;
}

void NamingGrid::choosePages() {
  pages_.clear();
  page_ = 0;
  const std::string_view language = ui_->language();
  const std::string_view code = language.substr(0, language.find_first_of("_-"));
  const std::vector<NamingPage>* own = nullptr;
  for (const std::string_view key : {language, code}) {
    if (const auto found = rules_->pages.find(key); found != rules_->pages.end()) {
      own = &found->second;
      break;
    }
  }
  const auto addOwn = [&](bool afterRows) {
    if (own == nullptr) {
      return;
    }
    for (const NamingPage& page : *own) {
      if (page.afterRows == afterRows) {
        pages_.push_back({.name = page.name, .rows = &page.rows});
      }
    }
  };
  addOwn(false);
  pages_.push_back({.name = rules_->rowsPage, .rows = &rules_->rows});
  addOwn(true);
  joinsHangul_ = std::ranges::any_of(pages_, [](const Page& page) {
    return std::ranges::any_of(*page.rows, [](const std::string& row) {
      return std::ranges::any_of(namingLettersOf(row),
                                 [](const std::string& letter) { return isHangulJamo(letter); });
    });
  });
  typedBeyondPages_ = std::ranges::any_of(rules_->typedBeyondPages, [&](const std::string& typed) {
    return typed == language || typed == code;
  });
}

bool NamingGrid::turnPage(int step) {
  if (pages_.size() < 2) {
    return false;
  }
  const std::size_t count = pages_.size();
  page_ = step > 0 ? (page_ + 1) % count : (page_ + count - 1) % count;
  return true;
}

std::string NamingGrid::letterAt(std::size_t side, std::size_t row, std::size_t column) const {
  // tickNamingBox: the left side's rows, then the right side's (NAMING_CHAR_PAGES[page * 2 + 1]).
  const std::vector<std::string>& rows = pages_.empty() ? rules_->rows : *pages_.at(page_).rows;
  const std::vector<std::string> letters = namingLettersOf(rows.at(row + (side * sideRows())));
  return column < letters.size() ? letters[column] : std::string{Blank};
}

bool NamingGrid::knows(std::string_view letter) const {
  if (letter == Blank) {
    return true;
  }
  if (std::ranges::any_of(pages_, [&](const Page& page) { return rowsHave(*page.rows, letter); })) {
    return true;
  }
  return typedBeyondPages_ && isEastAsian(letter) && ui_->fontsDraw(letter);
}

bool NamingGrid::under(const std::string& id, glm::vec2 point) const {
  const auto rect = ui_->elementRect(NamingBoxDocument, id);
  return rect && rectHolds(*rect, point);
}

std::optional<NamingSpot> NamingGrid::spotAt(glm::vec2 point) const {
  if (under("button-back", point)) {
    return NamingSpot{.button = NamingButton::Back};
  }
  if (under("button-ok", point)) {
    return NamingSpot{.button = NamingButton::Ok};
  }
  const std::size_t columns = rules_->columns;
  for (std::size_t row = 0; row < sideRows(); ++row) {
    if (!under(std::format("row-{}", row), point)) {
      continue;
    }
    for (std::size_t column = 0; column < columns * 2; ++column) {
      if (under(std::format("cell-{}-{}", row, column), point)) {
        return NamingSpot{.button = std::nullopt,
                          .side = column / columns,
                          .row = row,
                          .column = column % columns};
      }
    }
  }
  return std::nullopt;
}

std::optional<int> NamingGrid::arrowAt(glm::vec2 point) const {
  for (const auto [id, step] : {std::pair{PagePreviousId, -1}, std::pair{PageNextId, 1}}) {
    if (under(std::string{id}, point)) {
      return step;
    }
  }
  return std::nullopt;
}

void NamingGrid::addPageSettings(screens::ScreenSettings& settings) const {
  settings.push_back(
      {.name = std::format("{}.pages", Prefix), .value = static_cast<double>(pages_.size())});
  settings.push_back({.name = std::format("{}.page", Prefix), .value = static_cast<double>(page_)});
  settings.push_back(
      {.name = std::format("{}.page_name", Prefix),
       .value = pages_.empty() ? std::string{} : std::string{pages_.at(page_).name}});
}

void NamingGrid::addCellSettings(screens::ScreenSettings& settings) const {
  const std::size_t columns = rules_->columns;
  for (std::size_t row = 0; row < sideRows(); ++row) {
    for (std::size_t column = 0; column < columns * 2; ++column) {
      settings.push_back({.name = std::format("{}.cell.{}.{}", Prefix, row, column),
                          .value = letterAt(column / columns, row, column % columns)});
    }
  }
}

} // namespace dwe::app
