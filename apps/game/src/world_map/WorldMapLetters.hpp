#pragma once

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace dwe::app {

// The row of letters that may come next in the search, to write one by one with a pad.
class WorldMapLetters {
public:
  [[nodiscard]] const std::vector<std::string>& all() const { return all_; }
  [[nodiscard]] std::size_t at() const { return at_; }
  // Whether the pad is on them and not on the results.
  [[nodiscard]] bool held() const { return held_; }

  void set(std::vector<std::string> letters) {
    all_ = std::move(letters);
    at_ = 0;
  }
  void hold(bool held) { held_ = held; }
  void step(int columns);
  // The one the pad is on; empty with none.
  [[nodiscard]] std::string current() const;

private:
  std::vector<std::string> all_;
  std::size_t at_ = 0;
  bool held_ = true;
};

// A row of `count` some steps away, kept inside.
[[nodiscard]] std::size_t rowMoved(std::size_t from, int by, std::size_t count);

} // namespace dwe::app
