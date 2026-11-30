#pragma once

#include <cstddef>

namespace dwe::platform {

// One read of a program's output: its bytes, and whether nothing more will come.
struct OutputChunk {
  static constexpr std::size_t Capacity = 4096;

  std::size_t size = 0;
  bool ended = false;
};

} // namespace dwe::platform
