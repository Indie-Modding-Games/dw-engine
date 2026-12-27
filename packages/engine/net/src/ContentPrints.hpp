#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <string_view>

namespace dwe::net {

// Content that another player may lack: a hash of it, its English name for the messages and, for a
// species, its stage.
struct ContentPrint {
  std::string print;
  std::string name;
  std::int32_t level = 0;
  friend bool operator==(const ContentPrint&, const ContentPrint&) = default;
};

// What this machine has of it, by id: each installed species. Content that both always have alike
// is not here, and travels with an empty print.
using ContentPrints = std::map<std::string, ContentPrint, std::less<>>;

enum class PrintCheck : std::uint8_t {
  Same,
  // The other machine has it and this one does not.
  Missing,
  // Both have it, but not the same.
  Differs,
};

// Empty for content that is not among `own`.
[[nodiscard]] ContentPrint printOf(const ContentPrints& own, std::string_view id);

// The other machine's `print` of `id` against this one's.
[[nodiscard]] PrintCheck checkPrint(const ContentPrints& own, std::string_view id,
                                    std::string_view print);

} // namespace dwe::net
