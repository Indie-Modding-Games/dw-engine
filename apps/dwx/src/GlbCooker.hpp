#pragma once

#include <CoreError.hpp>

#include <cstddef>
#include <span>
#include <vector>

#include "cook.hpp"

namespace dwe::dwx {

// The game loads binary glTF as dwx extract writes it; cooking only checks the header so a broken
// file fails here rather than at load time.
core::Result<std::vector<std::byte>> checkGlb(std::span<const std::byte> source,
                                              const CookOptions& options);

} // namespace dwe::dwx
