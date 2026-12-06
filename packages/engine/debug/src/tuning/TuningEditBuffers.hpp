#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>

#include "TuningModel.hpp"

namespace dwe::debug {

// The text fields of the tuning panel's values while they are edited, one per section and path.
class TuningEditBuffers {
public:
  using Buffer = std::array<char, 256>;

  // The buffer of a value's field, filled with its value when the field is new or the ruleset
  // revision moved since the last call.
  Buffer& of(const TuningSection& section, const TuningNode& node, std::uint64_t revision);

  // Puts a value's text back in its field, cut to the field's size.
  static void fill(Buffer& buffer, std::string_view text);

private:
  std::map<std::string, Buffer, std::less<>> buffers_;
  std::uint64_t revision_ = 0;
};

} // namespace dwe::debug
