#pragma once

#include <dwe/core/error.hpp>
#include <dwe/core/yaml.hpp>
#include <dwe/game/inventory/inventory_yaml.hpp>
#include <dwe/game/save/sections.hpp>

#include <string_view>
#include <utility>
#include <vector>

namespace dwe::session {

class InventoryAdapter;

inline constexpr std::string_view ItemsSetAsideName = "items_set_aside";

// The stacks of a saved bag whose items no mounted pack has, such as a removed mod's (D11,
// apps/docs/architecture/optional-content.md). They live in a section of their own, which a game
// without this section leaves untouched, so a save written without the mod still has them; once
// the mod is back they go back into the bag.
class ItemsSetAside final : public game::save::SectionSerializer {
public:
  explicit ItemsSetAside(InventoryAdapter& adapter) : adapter_(&adapter) {}

  void reset(std::vector<game::inventory::DroppedStack> stacks) { stacks_ = std::move(stacks); }
  [[nodiscard]] const std::vector<game::inventory::DroppedStack>& stacks() const { return stacks_; }

  [[nodiscard]] core::Result<core::YamlNode> write() const override;
  core::Result<void> read(const core::YamlNode& state) override;
  core::Result<void> readMissing() override { return {}; }

private:
  void giveBack(const game::inventory::DroppedStack& stack);

  InventoryAdapter* adapter_;
  std::vector<game::inventory::DroppedStack> stacks_;
};

} // namespace dwe::session
