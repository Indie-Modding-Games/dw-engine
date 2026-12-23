#pragma once

#include <WorldChartSearch.hpp>

#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "world_map/WorldMapLetters.hpp"

namespace dwe::app {

// The search box of the world map: what is written in it, the points it finds and the one the keys
// are on. With a pad, the letters that may come next are picked one by one from a row over them.
class WorldMapSearch {
public:
  [[nodiscard]] bool isOpen() const { return open_; }
  [[nodiscard]] const std::string& text() const { return text_; }
  [[nodiscard]] const std::vector<std::string>& results() const { return results_; }
  [[nodiscard]] std::size_t picked() const { return picked_; }
  [[nodiscard]] WorldMapLetters& letters() { return letters_; }
  [[nodiscard]] const WorldMapLetters& letters() const { return letters_; }

  // Empty each time.
  void open();
  void close() { open_ = false; }
  // What it looks in: the names the document reported.
  void setNames(std::vector<game::world_chart::SearchEntry> names);
  void write(std::string_view text);
  // Takes the last letter back.
  void erase();
  void step(int rows);
  // Writes the letter the pad is on.
  void writeLetter();

private:
  void look();

  bool open_ = false;
  std::string text_;
  std::vector<std::string> results_;
  std::size_t picked_ = 0;
  WorldMapLetters letters_;
  std::vector<game::world_chart::SearchEntry> names_;
};

} // namespace dwe::app
