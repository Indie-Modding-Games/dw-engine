#include <algorithm>
#include <format>
#include <iterator>
#include <optional>
#include <set>
#include <string>
#include <utility>

#include "exe/TableReferences.hpp"

namespace dwe::formats::exe {

using core::YamlNode;

namespace {

using yaml::number;
using yaml::numbers;
using yaml::quoted;

} // namespace

YamlNode evolutionDocument(const ExeEvolutionTables& tables, TableReferences& refs) {
  YamlNode requirements = YamlNode::sequence();
  for (std::size_t i = 0; i < tables.evolutionRequirements.size(); ++i) {
    const EvoRequirements& r = tables.evolutionRequirements[i];
    const std::string where = std::format("EVOLUTION_REQS[{}]", i);
    YamlNode node = YamlNode::mapping();
    node.set("target", refs.digimonAt(i, where));
    node.set("index", number(i));
    node.set("digimon", refs.digimonRef(r.digimon, where));
    node.set("hp", number(r.hp));
    node.set("mp", number(r.mp));
    node.set("offense", number(r.offense));
    node.set("defense", number(r.defense));
    node.set("speed", number(r.speed));
    node.set("brain", number(r.brain));
    node.set("care", number(r.care));
    node.set("weight", number(r.weight));
    node.set("discipline", number(r.discipline));
    node.set("happiness", number(r.happiness));
    node.set("battles", number(r.battles));
    node.set("techs", number(r.techs));
    node.set("flags", number(r.flags));
    requirements.append(std::move(node));
  }
  YamlNode gains = YamlNode::sequence();
  for (std::size_t i = 0; i < tables.evolutionStatsGains.size(); ++i) {
    const EvoStatsGains& g = tables.evolutionStatsGains[i];
    const std::string where = std::format("EVOLUTION_STATS_GAINS[{}]", i);
    YamlNode node = YamlNode::mapping();
    node.set("target", refs.digimonAt(i, where));
    node.set("index", number(i));
    node.set("hp", number(g.hp));
    node.set("mp", number(g.mp));
    node.set("offense", number(g.offense));
    node.set("defense", number(g.defense));
    node.set("speed", number(g.speed));
    node.set("brains", number(g.brains));
    node.set("target_digimon", refs.digimonRef(g.targetDigimon, where));
    gains.append(std::move(node));
  }
  YamlNode paths = YamlNode::sequence();
  for (std::size_t i = 0; i < tables.evolutionPaths.size(); ++i) {
    const EvolutionPath& path = tables.evolutionPaths[i];
    const std::string where = std::format("EVOLUTION_PATHS[{}]", i);
    YamlNode node = YamlNode::mapping();
    node.set("digimon", refs.digimonAt(i + 1, where));
    node.set("index", number(i));
    YamlNode from = YamlNode::sequence();
    for (const std::int8_t id : path.from) {
      from.append(refs.digimonRef(id, where));
    }
    YamlNode to = YamlNode::sequence();
    for (const std::int8_t id : path.to) {
      to.append(refs.digimonRef(id, where));
    }
    node.set("from", std::move(from));
    node.set("to", std::move(to));
    paths.append(std::move(node));
  }
  YamlNode root = YamlNode::mapping();
  root.set("requirements", std::move(requirements));
  root.set("stats_gains", std::move(gains));
  root.set("paths", std::move(paths));
  return root;
}
YamlNode evolutionChartDocument(const ExeEvolutionTables& tables, TableReferences& refs) {
  YamlNode entries = YamlNode::sequence();
  for (std::size_t i = 0; i < tables.evolutionChart.size(); ++i) {
    const auto& entry = tables.evolutionChart[i];
    if (i + 1 >= refs.ids().digimon.size()) {
      refs.note("EVO_CHART_BOXES entry has no species id");
      continue;
    }
    YamlNode node = YamlNode::mapping();
    node.set("digimon", quoted(refs.ids().digimon[i + 1]));
    node.set("index", number(i + 1));
    node.set("x", number(entry.x));
    node.set("y", number(entry.y));
    node.set("u", number(entry.u));
    node.set("v", number(entry.v));
    node.set("palette", number(entry.palette));
    entries.append(std::move(node));
  }
  YamlNode root = YamlNode::mapping();
  root.set("image", quoted("texture/etcdat/sboy"));
  root.set("entries", std::move(entries));
  return root;
}
YamlNode chartDetailDocument(const ExeEvolutionTables& tables) {
  const auto& detail = *tables.evolutionChartDetail;
  YamlNode root = YamlNode::mapping();
  const auto records = [](const auto& values) {
    YamlNode list = YamlNode::sequence();
    for (const auto& value : values)
      list.append(numbers(value));
    return list;
  };
  root.set("lines", records(detail.lines));
  root.set("colors", records(detail.colors));
  root.set("sprites", records(detail.sprites));
  root.set("insets", records(detail.insets));
  return root;
}
YamlNode raiseDocument(const ExeEvolutionTables& tables, TableReferences& refs) {
  YamlNode list = YamlNode::sequence();
  for (std::size_t i = 0; i < tables.raiseData.size(); ++i) {
    const RaiseData& r = tables.raiseData[i];
    const std::string where = std::format("RAISE_DATA[{}]", i);
    YamlNode node = YamlNode::mapping();
    node.set("digimon", refs.digimonAt(i, where));
    node.set("index", number(i));
    node.set("hunger_times", numbers(r.hungerTimes));
    node.set("energy_cap", number(r.energyCap));
    node.set("energy_threshold", number(r.energyThreshold));
    node.set("energy_usage", number(r.energyUsage));
    node.set("poop_timer", number(r.poopTimer));
    node.set("unknown_0e", number(r.unknown0E));
    node.set("poop_size", number(r.poopSize));
    node.set("favorite_food",
             refs.reference<std::uint8_t>(refs.ids().items, r.favoriteFood, NoneU8, where));
    node.set("sleep_cycle", number(r.sleepCycle));
    node.set("favored_region", number(r.favoredRegion));
    node.set("training_type", number(r.trainingType));
    node.set("default_weight", number(r.defaultWeight));
    node.set("view", yaml::vector3(r.viewX, r.viewY, r.viewZ));
    list.append(std::move(node));
  }
  YamlNode root = YamlNode::mapping();
  root.set("raise", std::move(list));
  return root;
}

} // namespace dwe::formats::exe
