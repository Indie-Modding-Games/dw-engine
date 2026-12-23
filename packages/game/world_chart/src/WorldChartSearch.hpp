#pragma once

#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::game::world_chart {

// A text without what a search should not mind: capitals and the accents of Latin letters.
[[nodiscard]] std::string foldedText(std::string_view text);

// Something the search finds, by any of its texts.
struct SearchEntry {
  std::string id;
  std::vector<std::string> texts;
};

// The entries with the query in one of their texts, in their order; those that start with it first.
// An empty query finds nothing.
[[nodiscard]] std::vector<std::string> searchChart(std::span<const SearchEntry> entries,
                                                   std::string_view query, std::size_t most);

// The letters that go on with the query in some text, in order: the first ones of all with an empty
// query. A space only comes after one.
[[nodiscard]] std::vector<std::string> lettersAfter(std::span<const SearchEntry> entries,
                                                    std::string_view query);

} // namespace dwe::game::world_chart
