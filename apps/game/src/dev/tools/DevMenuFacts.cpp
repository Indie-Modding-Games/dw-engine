#include "DevMenuFacts.hpp"

#include <array>
#include <cstddef>
#include <format>
#include <string_view>
#include <utility>

namespace dwe::app {
namespace {

using game::partner::Stat;

void addPartner(screens::ScreenSettings& out, const session::PartnerView& partner) {
  const auto add = [&out](std::string_view name, ui::UiValue value) {
    out.push_back({.name = std::format("dev_menu.partner.{}", name), .value = std::move(value)});
  };
  constexpr std::array<std::string_view, game::partner::StatCount> StatNames{
      "hp", "mp", "offense", "defense", "speed", "brains"};
  add("name", partner.nickname);
  add("species", partner.species);
  add("level", static_cast<double>(std::to_underlying(partner.level)));
  for (const Stat stat : game::partner::AllStats) {
    add(StatNames.at(static_cast<std::size_t>(stat)), static_cast<double>(partner.stats[stat]));
  }
  add("happiness", static_cast<double>(partner.meters.happiness.value));
  add("discipline", static_cast<double>(partner.meters.discipline.value));
  add("tiredness", static_cast<double>(partner.meters.tiredness.value));
  add("weight", static_cast<double>(partner.meters.weight.value));
  add("care", static_cast<double>(partner.record.careMistakes));
  add("lives", static_cast<double>(partner.lives));
}

} // namespace

std::int32_t nextOpenCup(const DevMenuFacts& facts) {
  const auto count = static_cast<std::int32_t>(facts.days.size());
  for (std::int32_t ahead = 1; ahead <= count; ++ahead) {
    const std::int32_t day = (facts.time.day + ahead) % count;
    if (facts.days[static_cast<std::size_t>(day)].open) {
      return day + 1;
    }
  }
  return 0;
}

screens::ScreenSettings devMenuFactSettings(const DevMenuFacts& facts) {
  screens::ScreenSettings out{
      {.name = "dev_menu.day", .value = static_cast<double>(facts.time.day + 1)},
      {.name = "dev_menu.year", .value = static_cast<double>(facts.time.year + 1)},
      {.name = "dev_menu.days_per_year", .value = static_cast<double>(facts.daysPerYear)},
      {.name = "dev_menu.hour", .value = static_cast<double>(facts.time.hour)},
      {.name = "dev_menu.minute", .value = static_cast<double>(facts.time.minute)},
      {.name = "dev_menu.clock_speed", .value = facts.clockSpeed},
      {.name = "dev_menu.can_jump", .value = facts.canJump},
      {.name = "dev_menu.money", .value = static_cast<double>(facts.money)},
      {.name = "dev_menu.map", .value = facts.map},
      {.name = "dev_menu.next_cup", .value = static_cast<double>(nextOpenCup(facts))},
  };
  addPartner(out, facts.partner);
  for (std::size_t day = 0; day < facts.days.size(); ++day) {
    out.push_back(
        {.name = std::format("dev_menu.days.{}.cup", day + 1), .value = facts.days[day].cup});
    out.push_back(
        {.name = std::format("dev_menu.days.{}.open", day + 1), .value = facts.days[day].open});
  }
  return out;
}

} // namespace dwe::app
