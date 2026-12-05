#include <BattleMessages.hpp>
#include <BattleRules.hpp>
#include <CoreYaml.hpp>
#include <YamlReader.hpp>

#include <cstdint>
#include <string_view>
#include <vector>

#include "rules/value_reader.hpp"

namespace dwe::game::battle {

namespace {

CoopScalingTable readCoopScalingTable(ValueReader& in, const YamlNode& node,
                                      std::string_view what) {
  if (!in.group(node, what,
                {"hp_percent", "mp_percent", "offense_percent", "finisher_fill_percent"})) {
    return {};
  }
  const auto row = [&](std::string_view key) {
    auto values = in.numbers<CoopScalingPartners>(node, key, false);
    for (const std::int32_t value : values) {
      if (in.yaml().ok() && value <= 0) {
        in.yaml().fail(in.field(node, key), messages::formatMessage(messages::NotPositive, key));
      }
    }
    return values;
  };
  return {.hpPercent = row("hp_percent"),
          .mpPercent = row("mp_percent"),
          .offensePercent = row("offense_percent"),
          .finisherFillPercent = row("finisher_fill_percent")};
}

} // namespace

VersusRules readVersus(ValueReader& in, const YamlNode& node) {
  if (!in.group(node, "versus", {"series", "time_limit_seconds", "arenas"})) {
    return {};
  }
  VersusRules versus{
      .series = {}, .timeLimitSeconds = in.positive(node, "time_limit_seconds"), .arenas = {}};
  for (const YamlNode& item : in.yaml().sequence(in.field(node, "series"), "series")) {
    const auto battles = in.yaml().integer<std::int32_t>(item);
    if (in.yaml().ok() && battles <= 0) {
      in.yaml().fail(item, messages::formatMessage(messages::NotPositive, "series"));
    }
    versus.series.push_back(battles);
  }
  for (const YamlNode& item : in.yaml().sequence(in.field(node, "arenas"), "arenas")) {
    const auto arena = in.yaml().integer<std::int32_t>(item);
    if (in.yaml().ok() && arena < 0) {
      in.yaml().fail(item, messages::formatMessage(messages::NotPositive, "arenas"));
    }
    versus.arenas.push_back(arena);
  }
  return versus;
}

CoopScalingRules readCoopScaling(ValueReader& in, const YamlNode& node) {
  if (!in.group(node, "coop_scaling",
                {"normal", "fixed", "helper_hp_percent", "hard_hp_bonus_percent"})) {
    return {};
  }
  return {.normal = readCoopScalingTable(in, in.field(node, "normal"), "normal"),
          .fixed = readCoopScalingTable(in, in.field(node, "fixed"), "fixed"),
          .helperHpPercent = in.count(node, "helper_hp_percent"),
          .hardHpBonusPercent = in.count(node, "hard_hp_bonus_percent")};
}

EnemyDifficultyRules readEnemyDifficulty(ValueReader& in, const YamlNode& node) {
  if (!in.group(node, "enemy_difficulty",
                {"hp_percent", "offense_percent", "defense_percent", "speed_percent",
                 "brain_percent", "finisher_power_percent", "damage_floor_percent", "hp_cap",
                 "stat_cap", "fixed_fights", "late"})) {
    return {};
  }
  const YamlNode& late = in.field(node, "late");
  if (!in.group(late, "late", {"from_hp", "full_hp", "hp_percent", "damage_floor_percent"})) {
    return {};
  }
  EnemyDifficultyRules rules{.hpPercent = in.positive(node, "hp_percent"),
                             .offensePercent = in.positive(node, "offense_percent"),
                             .defensePercent = in.positive(node, "defense_percent"),
                             .speedPercent = in.positive(node, "speed_percent"),
                             .brainPercent = in.positive(node, "brain_percent"),
                             .finisherPowerPercent = in.positive(node, "finisher_power_percent"),
                             .damageFloorPercent = in.percent(node, "damage_floor_percent"),
                             .hpCap = in.positive(node, "hp_cap"),
                             .statCap = in.positive(node, "stat_cap"),
                             .fixedFights = in.yaml().boolean(in.field(node, "fixed_fights")),
                             .lateFromHp = in.count(late, "from_hp"),
                             .lateFullHp = in.count(late, "full_hp"),
                             .lateHpPercent = in.positive(late, "hp_percent"),
                             .lateFloorPercent = in.percent(late, "damage_floor_percent")};
  in.ordered(late, "from_hp", rules.lateFromHp, "full_hp", rules.lateFullHp);
  return rules;
}

JoiningRules readJoining(ValueReader& in, const YamlNode& node) {
  JoiningRules joining;
  if (!in.group(node, "joining",
                {"chances", "untyped_chance", "bell_item", "bell_roll", "repel_item", "repel_roll"},
                {"concave_maps"})) {
    return joining;
  }
  const std::span<const YamlNode> rows =
      in.yaml().sequence(in.field(node, "chances"), "chances", 3);
  for (std::size_t row = 0; row < rows.size(); ++row) {
    const std::span<const YamlNode> cells = in.yaml().sequence(rows[row], "a row of chances", 3);
    for (std::size_t column = 0; column < cells.size(); ++column) {
      joining.chances.at(row).at(column) = in.percentOf(cells[column], "chances");
    }
  }
  joining.untypedChance = in.percent(node, "untyped_chance");
  joining.bellItem = in.text(node, "bell_item");
  joining.bellRoll = in.any(node, "bell_roll");
  joining.repelItem = in.text(node, "repel_item");
  joining.repelRoll = in.any(node, "repel_roll");
  if (const YamlNode* maps = node.find("concave_maps")) {
    for (const YamlNode& map : in.yaml().sequence(*maps, "concave_maps")) {
      joining.concaveMaps.push_back(in.yaml().text(map));
    }
  }
  return joining;
}

} // namespace dwe::game::battle
