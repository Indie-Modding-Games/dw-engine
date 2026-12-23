#include "world_map/WorldMapSearch.hpp"

#include <algorithm>

namespace dwe::app {

namespace {

constexpr std::size_t MostResults = 7;
constexpr std::size_t LongestText = 48;

// Whether a byte goes on with a letter of several (UTF-8).
bool goesOn(char byte) {
  return (static_cast<unsigned char>(byte) & 0xC0U) == 0x80U;
}

} // namespace

void WorldMapSearch::open() {
  open_ = true;
  letters_.hold(true);
  text_.clear();
  look();
}

void WorldMapSearch::setNames(std::vector<game::world_chart::SearchEntry> names) {
  names_ = std::move(names);
  look();
}

void WorldMapSearch::write(std::string_view text) {
  if (!text.empty() && text_.size() + text.size() <= LongestText) {
    text_ += text;
    letters_.hold(false);
    look();
  }
}

void WorldMapSearch::erase() {
  while (!text_.empty() && goesOn(text_.back())) {
    text_.pop_back();
  }
  if (!text_.empty()) {
    text_.pop_back();
  }
  look();
}

void WorldMapSearch::step(int rows) {
  if (letters_.held()) {
    letters_.hold(rows <= 0 || results_.empty());
  } else if (rows < 0 && picked_ == 0) {
    letters_.hold(true);
  } else {
    picked_ = rowMoved(picked_, rows, results_.size());
  }
}

void WorldMapSearch::writeLetter() {
  write(letters_.current());
  letters_.hold(true);
}

void WorldMapSearch::look() {
  results_ = game::world_chart::searchChart(names_, text_, MostResults);
  letters_.set(game::world_chart::lettersAfter(names_, text_));
  picked_ = 0;
}

} // namespace dwe::app
