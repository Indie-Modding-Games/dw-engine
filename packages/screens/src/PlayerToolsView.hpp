#pragma once

#include <InventoryTools.hpp>
#include <ItemTable.hpp>
#include <ScreenSettings.hpp>

#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string_view>

namespace dwe::screens {

// The list the player page's tool slots read: player.tool.<n>.<field> and player.tool.count.
inline constexpr std::string_view PlayerToolList = "player.tool";

// How full a tool's gauge is (the poop kit's bag: piles in it and room).
struct ToolGauge {
  std::int32_t filled = 0;
  std::int32_t capacity = 0;
};

using ToolGaugeOf = std::function<std::optional<ToolGauge>(std::string_view gauge)>;

// The slots' settings: id, owned, sprite (a skin sprite, or empty), icon and icon_rect (the
// item's icon, for a skin without the sprite), gauge ("3/5", or empty) and gauge_full.
[[nodiscard]] ScreenSettings playerToolSettings(std::span<const game::inventory::ToolSlot> slots,
                                                const assets::ItemTable& items,
                                                const ToolGaugeOf& gaugeOf);

} // namespace dwe::screens
