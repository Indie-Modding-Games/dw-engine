#include <BagView.hpp>
#include <PlayerToolsView.hpp>

#include <format>
#include <string>

namespace dwe::screens {

ScreenSettings playerToolSettings(std::span<const game::inventory::ToolSlot> slots,
                                  const assets::ItemTable& items, const ToolGaugeOf& gaugeOf) {
  ScreenSettings settings{
      {.name = listCountName(PlayerToolList), .value = static_cast<double>(slots.size())}};
  for (std::size_t index = 0; index < slots.size(); ++index) {
    const game::inventory::ToolRule& rule = *slots[index].rule;
    const auto put = [&](std::string_view field, ui::UiValue value) {
      settings.push_back(
          {.name = listEntryName(PlayerToolList, index, field), .value = std::move(value)});
    };
    ItemIconView icon;
    if (const auto& shown = rule.icon ? rule.icon : rule.item) {
      if (const assets::ItemEntry* entry = items.find(*shown)) {
        icon = itemIconOf(*entry).value_or(ItemIconView{});
      }
    }
    std::optional<ToolGauge> gauge;
    if (rule.gauge && gaugeOf && slots[index].owned) {
      gauge = gaugeOf(*rule.gauge);
    }
    put("id", rule.id);
    put("owned", slots[index].owned);
    put("sprite", rule.sprite.value_or(""));
    put("icon", std::move(icon.image));
    put("icon_rect", std::move(icon.rect));
    put("gauge", gauge ? std::format("{}/{}", gauge->filled, gauge->capacity) : std::string{});
    put("gauge_full", gauge.has_value() && gauge->filled >= gauge->capacity);
  }
  return settings;
}

} // namespace dwe::screens
