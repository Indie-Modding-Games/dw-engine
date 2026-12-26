#include <BagView.hpp>
#include <CareMenuView.hpp>
#include <FieldHudView.hpp>
#include <NameKeys.hpp>
#include <ScreensFieldKeys.hpp>

#include <algorithm>
#include <array>
#include <limits>
#include <optional>
#include <utility>

namespace dwe::screens {
namespace {

using game::partner::Condition;

constexpr std::int64_t NoDeadline = std::numeric_limits<std::int64_t>::max();

// The conditions in the original bubble's order (partner_impl.c: handleConditionBubble), which
// breaks a tie of deadlines.
constexpr std::array<std::pair<Condition, CareNeed>, 6> ConditionNeeds{{
    {Condition::Sleepy, CareNeed::Sleep},
    {Condition::Tired, CareNeed::Tired},
    {Condition::Hungry, CareNeed::Hunger},
    {Condition::NeedsToilet, CareNeed::Toilet},
    {Condition::Injured, CareNeed::Injured},
    {Condition::Sick, CareNeed::Sick},
}};

constexpr std::string_view FilterField = "filter";
constexpr std::string_view UrgentField = "urgent";
constexpr std::string_view SlotField = "slot";
constexpr std::string_view ItemField = "item";
constexpr std::string_view ItemCountField = "item_count";
constexpr double NoSlot = -1.0;

struct Ranked {
  CareRow row;
  std::int64_t deadline = NoDeadline;
};

void addKind(std::string& kinds, std::string_view kind) {
  if (!kinds.empty()) {
    kinds += ' ';
  }
  kinds += kind;
}

std::optional<ItemIconView> firstIconHealing(const assets::ItemTable& items,
                                             const game::inventory::ItemEffects& effects,
                                             assets::ItemHandler handler) {
  for (const assets::ItemEntry& entry : items.entries()) {
    const auto effect = effects.resolve(entry.id);
    if (effect && effect->handler == handler) {
      if (auto icon = itemIconOf(entry)) {
        return icon;
      }
    }
  }
  return std::nullopt;
}

} // namespace

bool lowPool(std::int32_t current, std::int32_t max) {
  return max > 0 &&
         static_cast<std::int64_t>(current) * 100 < static_cast<std::int64_t>(LowPoolPercent) * max;
}

bool CareMenuView::urgent() const {
  return std::ranges::any_of(rows, &CareRow::urgent);
}

std::optional<CareItem> toiletItemOf(const game::inventory::Inventory& inventory,
                                     const assets::ItemTable& items,
                                     const game::inventory::ItemEffects& effects) {
  const NameKeys names{nullptr, &items, nullptr};
  const auto slots = inventory.slots();
  for (std::size_t index = 0; index < slots.size(); ++index) {
    const auto& stack = slots[index];
    if (!stack) {
      continue;
    }
    const auto effect = effects.resolve(items.at(stack->item).id);
    if (effect && effect->relievesToilet) {
      return CareItem{.slot = index, .nameKey = names.item(stack->item), .count = stack->count};
    }
  }
  return std::nullopt;
}

CareMenuView careMenuViewOf(const session::PartnerView& partner, std::int64_t urgentFrames,
                            const std::optional<CareItem>& toilet) {
  if (!partner.alive) {
    return {};
  }
  std::vector<Ranked> timed;
  std::vector<CareRow> untimed;
  for (const auto& [condition, need] : ConditionNeeds) {
    if (!partner.conditions.has(condition)) {
      continue;
    }
    const std::optional<std::int64_t> frames = partner.needDeadlines.framesToHarm(condition);
    const bool urgent = need == CareNeed::Sick || (frames.has_value() && *frames <= urgentFrames);
    CareRow row{
        .need = need, .urgent = urgent, .item = need == CareNeed::Toilet ? toilet : std::nullopt};
    if (frames) {
      timed.push_back({.row = std::move(row), .deadline = *frames});
    } else {
      untimed.push_back(std::move(row));
    }
  }
  std::ranges::stable_sort(timed, {}, &Ranked::deadline);
  CareMenuView view;
  for (const Ranked& ranked : timed) {
    view.rows.push_back(ranked.row);
  }
  if (lowPool(partner.currentHp, partner.stats[game::partner::Stat::Hp])) {
    view.rows.push_back({.need = CareNeed::LowHp, .urgent = true});
  }
  if (lowPool(partner.currentMp, partner.stats[game::partner::Stat::Mp])) {
    view.rows.push_back({.need = CareNeed::LowMp, .urgent = false});
  }
  view.rows.insert(view.rows.end(), untimed.begin(), untimed.end());
  if (partner.scoldCounts) {
    view.rows.push_back({.need = CareNeed::Scold, .urgent = false});
  }
  std::ranges::stable_partition(view.rows, &CareRow::urgent);
  return view;
}

std::string_view careNeedId(CareNeed need) {
  switch (need) {
  case CareNeed::Hunger:
    return "hunger";
  case CareNeed::Sleep:
    return "sleep";
  case CareNeed::Toilet:
    return "toilet";
  case CareNeed::Tired:
    return "tired";
  case CareNeed::Injured:
    return "injured";
  case CareNeed::Sick:
    return "sick";
  case CareNeed::LowHp:
    return "low_hp";
  case CareNeed::LowMp:
    return "low_mp";
  case CareNeed::Scold:
    return "scold";
  }
  return "hunger";
}

std::string_view careFilterOf(CareNeed need) {
  switch (need) {
  case CareNeed::Hunger:
    return "food";
  case CareNeed::Injured:
  case CareNeed::Sick:
    return "medicine";
  case CareNeed::LowHp:
    return "hp";
  case CareNeed::LowMp:
    return "mp";
  case CareNeed::Sleep:
  case CareNeed::Toilet:
  case CareNeed::Tired:
  case CareNeed::Scold:
    return "";
  }
  return "";
}

std::string careKindsOf(const game::inventory::ItemEffect& effect) {
  std::string kinds;
  if (effect.handler == assets::ItemHandler::Food) {
    addKind(kinds, "food");
  }
  if (effect.healing.hp > 0) {
    addKind(kinds, "hp");
  }
  if (effect.healing.mp > 0) {
    addKind(kinds, "mp");
  }
  if (effect.medicine) {
    addKind(kinds, "medicine");
  }
  return kinds;
}

ScreenSettings settingsOf(const CareMenuView& view) {
  ScreenSettings settings{
      {.name = std::string{CareRowList} + ".count", .value = static_cast<double>(view.rows.size())},
      {.name = std::string{CareUrgentSetting}, .value = view.urgent()},
  };
  for (std::size_t index = 0; index < view.rows.size(); ++index) {
    const CareRow& row = view.rows[index];
    settings.push_back({.name = listEntryName(CareRowList, index, NeedField),
                        .value = std::string{careNeedId(row.need)}});
    settings.push_back({.name = listEntryName(CareRowList, index, FilterField),
                        .value = std::string{careFilterOf(row.need)}});
    settings.push_back(
        {.name = listEntryName(CareRowList, index, UrgentField), .value = row.urgent});
    settings.push_back({.name = listEntryName(CareRowList, index, SlotField),
                        .value = row.item ? static_cast<double>(row.item->slot) : NoSlot});
    settings.push_back({.name = listEntryName(CareRowList, index, ItemField),
                        .value = row.item ? row.item->nameKey : std::string{}});
    settings.push_back({.name = listEntryName(CareRowList, index, ItemCountField),
                        .value = row.item ? static_cast<double>(row.item->count) : 0.0});
  }
  return settings;
}

ScreenSettings careAlertIconSettings(const assets::ItemTable& items,
                                     const game::inventory::ItemEffects& effects) {
  ScreenSettings settings;
  constexpr std::array<assets::ItemHandler, 2> Handlers{assets::ItemHandler::HpHealing,
                                                        assets::ItemHandler::MpHealing};
  for (std::size_t index = 0; index < Handlers.size(); ++index) {
    const ItemIconView icon =
        firstIconHealing(items, effects, Handlers.at(index)).value_or(ItemIconView{});
    settings.push_back(
        {.name = listEntryName(FieldHudAlertList, index, IconField), .value = icon.image});
    settings.push_back(
        {.name = listEntryName(FieldHudAlertList, index, IconRectField), .value = icon.rect});
  }
  return settings;
}

} // namespace dwe::screens
