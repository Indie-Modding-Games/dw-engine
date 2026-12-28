#pragma once

#include <Inventory.hpp>
#include <ItemEffects.hpp>
#include <ItemTable.hpp>
#include <PartnerView.hpp>
#include <ScreenSettings.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::screens {

// The care menu (an engine improvement, docs/guides/quality-of-life.md): the partner's needs
// now, the most urgent first, published with the field HUD (FieldHudRevisionSetting) as
// hud.care.<i>.need, .filter, .urgent, .slot, .item and .item_count, hud.care.count and
// hud.care.urgent.
inline constexpr std::string_view CareRowList = "hud.care";
inline constexpr std::string_view CareUrgentSetting = "hud.care.urgent";

enum class CareNeed : std::uint8_t {
  Hunger,
  Sleep,
  Toilet,
  Tired,
  Injured,
  Sick,
  LowHp,
  LowMp,
  Scold,
};

// HP or MP below this share of the maximum, in percent, is low.
inline constexpr std::int32_t LowPoolPercent = 30;

// An item of the bag that a row spends at once: its slot, its name's key and how many there are.
struct CareItem {
  std::size_t slot = 0;
  std::string nameKey;
  std::int32_t count = 0;

  friend bool operator==(const CareItem&, const CareItem&) = default;
};

struct CareRow {
  CareNeed need = CareNeed::Hunger;
  bool urgent = false;
  std::optional<CareItem> item = std::nullopt;

  friend bool operator==(const CareRow&, const CareRow&) = default;
};

struct CareMenuView {
  std::vector<CareRow> rows;

  [[nodiscard]] bool urgent() const;

  friend bool operator==(const CareMenuView&, const CareMenuView&) = default;
};

[[nodiscard]] bool lowPool(std::int32_t current, std::int32_t max);

// The rows: the urgent ones first, then the rest, each group with the needs with a deadline by how
// soon they do harm (needDeadlines), then low HP and MP, then the needs without one, then a scold
// that would count. A need with a deadline within `urgentFrames` is urgent, as are sickness and
// low HP. None for a partner that is not alive. `toilet` is what the toilet's row spends.
[[nodiscard]] CareMenuView careMenuViewOf(const session::PartnerView& partner,
                                          std::int64_t urgentFrames,
                                          const std::optional<CareItem>& toilet = std::nullopt);

// The bag's first item that relieves the partner (ItemEffect::relievesToilet), if it has one.
[[nodiscard]] std::optional<CareItem> toiletItemOf(const game::inventory::Inventory& inventory,
                                                   const assets::ItemTable& items,
                                                   const game::inventory::ItemEffects& effects);

// The need's id for the UI and its text keys (care_menu.need.<id>, care_menu.help.<id>).
[[nodiscard]] std::string_view careNeedId(CareNeed need);

// The kind of item the bag lists for the need (bag.slot.<i>.care): food, hp, mp or medicine;
// empty for a need no item answers.
[[nodiscard]] std::string_view careFilterOf(CareNeed need);

// The kinds an item answers, space-separated (food, hp, mp, medicine), from what it does.
[[nodiscard]] std::string careKindsOf(const game::inventory::ItemEffect& effect);

[[nodiscard]] ScreenSettings settingsOf(const CareMenuView& view);

// The icons of the low HP and low MP alerts (hud.alert.<i>.icon and .icon_rect): the first item of
// the table that heals HP, and the first that heals MP.
[[nodiscard]] ScreenSettings careAlertIconSettings(const assets::ItemTable& items,
                                                   const game::inventory::ItemEffects& effects);

} // namespace dwe::screens
