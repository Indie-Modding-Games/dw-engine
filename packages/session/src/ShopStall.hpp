#pragma once

#include <InventoryShop.hpp>
#include <ItemTable.hpp>
#include <YamlReader.hpp>

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace dwe::session {

// A counter that only sells its own items, at their value and with no baby discount: a story patch
// opens it with StallRoutine (apps/docs/modding/story.md, «Stalls»).
struct ShopStall {
  std::vector<std::string> items;

  friend bool operator==(const ShopStall&, const ShopStall&) = default;
};

// The shop section's `stalls`, each a list of item ids; none when the section leaves it out.
std::vector<ShopStall> readShopStalls(assets::YamlReader& reader, const core::YamlNode& section);

// The open stall's items as the shop's stock: no stock trigger is set and only its items are in.
class StallStock final : public game::inventory::StockTriggers {
public:
  void open(ShopStall stall) { stall_ = std::move(stall); }

  [[nodiscard]] bool isSet(std::int32_t /*trigger*/) const override { return false; }
  [[nodiscard]] bool stocksExtra(const assets::ItemEntry& item) const override;

private:
  ShopStall stall_;
};

} // namespace dwe::session
