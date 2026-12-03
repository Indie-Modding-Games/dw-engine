#pragma once

#include <dwe/core/error.hpp>

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::modules {

// Something a Lua mod or a UI addon adds while the game runs: a panel, a command of its own, a
// hook. The handle is the owner's reference to it (a Lua registry reference, for example).
struct DynamicEntry {
  std::string kind;
  std::string id;
  std::string owner;
  std::int64_t handle = 0;
};

// The one registry filled at run time (D1): only mods and addons register here; the features are
// joined by hand in the composition root. Removing an owner takes out everything it added, so a mod
// that fails is turned off alone (D11).
class DynamicRegistry {
public:
  // Fails when the kind already has an entry with that id.
  core::Result<void> add(DynamicEntry entry);
  void removeOwner(std::string_view owner);

  [[nodiscard]] const DynamicEntry* find(std::string_view kind, std::string_view id) const;
  [[nodiscard]] std::vector<const DynamicEntry*> entriesOf(std::string_view kind) const;

private:
  std::vector<DynamicEntry> entries_;
};

} // namespace dwe::modules
