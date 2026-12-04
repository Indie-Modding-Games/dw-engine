#pragma once

#include <dwe/core/error.hpp>
#include <dwe/game/field/field.hpp>

#include <cstdint>
#include <optional>

namespace dwe::features::field {

// How the other features move the player to another map: a map of the original by its index, the
// map shown again, or a scripted map change the field plays out.
class FieldWarpsPort {
public:
  FieldWarpsPort() = default;
  FieldWarpsPort(const FieldWarpsPort&) = delete;
  FieldWarpsPort& operator=(const FieldWarpsPort&) = delete;
  FieldWarpsPort(FieldWarpsPort&&) = delete;
  FieldWarpsPort& operator=(FieldWarpsPort&&) = delete;
  virtual ~FieldWarpsPort();

  virtual core::Result<void> enterOriginalMap(std::int32_t index, std::int32_t exit) = 0;
  // The map shown entered again, at `exit` or where the player stands.
  virtual core::Result<void> reloadMap(std::optional<std::int32_t> exit) = 0;
  virtual void startScriptedMapChange(game::field::MapChange change, bool showName) = 0;
};

} // namespace dwe::features::field
