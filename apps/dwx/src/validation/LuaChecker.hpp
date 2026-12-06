#pragma once

#include <AssetId.hpp>
#include <VirtualFileSystem.hpp>

#include <cstddef>
#include <regex>
#include <string_view>

#include "validation/ValidationLog.hpp"

namespace dwe::dwx::validation {

// The Lua of the packs: it compiles, and the player's scripted walks end where they aim.
class LuaChecker {
public:
  LuaChecker(const assets::VirtualFileSystem& stack, ValidationLog& log)
      : stack_(&stack), log_(&log) {}

  // A Lua file compiles: Lua reads it as text and nothing runs, in a state with no library.
  void check(const assets::AssetId& id, const assets::AssetSource& source);

private:
  // The original's own scripts have such walks; dwe ends them on the point (script_motion.cpp).
  void checkWalkTargets(const assets::AssetSource& source, std::string_view text);
  void checkWalkTarget(const assets::AssetSource& source, std::size_t line,
                       const std::smatch& match);

  const assets::VirtualFileSystem* stack_;
  ValidationLog* log_;
};

} // namespace dwe::dwx::validation
