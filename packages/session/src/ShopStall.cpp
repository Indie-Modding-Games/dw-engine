#include <ShopStall.hpp>

#include <algorithm>
#include <string_view>

namespace dwe::session {

namespace {

constexpr std::string_view StallsKey = "stalls";

} // namespace

std::vector<ShopStall> readShopStalls(assets::YamlReader& reader, const core::YamlNode& section) {
  std::vector<ShopStall> stalls;
  const core::YamlNode* listed = section.isMapping() ? section.find(StallsKey) : nullptr;
  if (listed == nullptr) {
    return stalls;
  }
  for (const core::YamlNode& stall : reader.sequence(*listed, StallsKey)) {
    ShopStall& added = stalls.emplace_back();
    for (const core::YamlNode& item : reader.sequence(stall, StallsKey)) {
      added.items.push_back(reader.text(item));
    }
  }
  return stalls;
}

bool StallStock::stocksExtra(const assets::ItemEntry& item) const {
  return std::ranges::contains(stall_.items, item.id);
}

} // namespace dwe::session
