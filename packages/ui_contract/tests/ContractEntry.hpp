#pragma once

#include <EntryId.hpp>

#include <cstdint>

namespace dwe::contract {

// The number of an entry, as the C keys carry it.
inline std::uint16_t entryOf(EntryId id) {
  return static_cast<std::uint16_t>(id);
}

} // namespace dwe::contract
