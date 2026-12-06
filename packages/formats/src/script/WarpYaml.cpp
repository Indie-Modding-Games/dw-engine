#include <ScriptWarps.hpp>
#include <ScriptYaml.hpp>

#include <yaml/yaml_values.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "script/WarpWalk.hpp"

namespace dwe::formats::script {

namespace {

using core::YamlNode;
using warp_walk::hasGuard;
using warp_walk::offsetAt;
using warp_walk::OffsetKey;
using warp_walk::ScriptOperand;

constexpr std::string_view RecursionKey = "recursion";
constexpr std::string_view ForgetKey = "forget";
constexpr std::string_view TriggersKey = "triggers";
constexpr std::array<std::string_view, 5> ViaNames = {"step", "confirm", "enter", "other", "talk"};

// Where a script place is: the script, and the offset when the listing has its own.
YamlNode siteToYaml(const ScriptPlace& place, const ScriptLookup& lookup) {
  YamlNode site = YamlNode::mapping();
  site.set(std::string{ScriptOperand}, yaml::number(place.script));
  if (const auto offset = offsetAt(lookup, place)) {
    site.set(std::string{OffsetKey}, yaml::number(*offset));
  }
  return site;
}

void setBranch(YamlNode& entry, const BranchTerm& branch) {
  YamlNode tests = YamlNode::sequence();
  for (const Condition& test : branch.tests) {
    tests.append(conditionToYaml(test));
  }
  entry.set("if", std::move(tests));
  entry.set("holds", yaml::boolean(branch.holds));
}

void setForget(YamlNode& entry, const ForgetTerm& forget, const ScriptLookup& lookup) {
  YamlNode site = siteToYaml(forget.place, lookup);
  if (!forget.triggers.empty()) {
    YamlNode triggers = YamlNode::sequence();
    for (const std::uint16_t trigger : forget.triggers) {
      triggers.append(yaml::number(trigger));
    }
    site.set(std::string{TriggersKey}, std::move(triggers));
  }
  entry.set(std::string{ForgetKey}, std::move(site));
}

YamlNode termToYaml(const GuardTerm& term, const ScriptLookup& lookup) {
  YamlNode entry = YamlNode::mapping();
  if (const auto* branch = std::get_if<BranchTerm>(&term.decision)) {
    setBranch(entry, *branch);
  } else if (const auto* choice = std::get_if<ChoiceTerm>(&term.decision)) {
    entry.set(choice->selection ? "selection" : "switch", yaml::number(choice->arm));
  } else if (const auto* forget = std::get_if<ForgetTerm>(&term.decision)) {
    setForget(entry, *forget, lookup);
  } else {
    const auto& recursion = std::get<RecursionTerm>(term.decision);
    entry.set(std::string{RecursionKey}, siteToYaml(recursion.routine, lookup));
  }
  return entry;
}

YamlNode guardToYaml(const PathGuard& guard, const ScriptLookup& lookup) {
  YamlNode node = YamlNode::mapping();
  if (guard.unstructured) {
    node.set("unstructured", yaml::boolean(true));
  }
  YamlNode terms = YamlNode::sequence();
  for (const GuardTerm& term : guard.terms) {
    terms.append(termToYaml(term, lookup));
  }
  node.set("terms", std::move(terms));
  return node;
}

YamlNode mapToYaml(const MapName& mapName, std::uint16_t map) {
  const auto name = mapName(map);
  return name ? YamlNode::scalar(*name) : yaml::number(map);
}

// Where a map change goes: the map, or the screen for a number no map has, and the exit.
YamlNode destinationToYaml(const MapName& mapName, std::uint16_t screen, std::int32_t exit) {
  YamlNode to = YamlNode::mapping();
  if (const auto name = mapName(screen)) {
    to.set("map", YamlNode::scalar(*name));
  } else {
    to.set("screen", yaml::number(screen));
  }
  to.set("exit", yaml::number(exit));
  return to;
}

// The script, section and offset an entry comes from.
YamlNode sourceToYaml(const ScriptPlace& place, std::uint16_t section, const ScriptLookup& lookup) {
  YamlNode source = YamlNode::mapping();
  source.set(std::string{ScriptOperand}, yaml::number(place.script));
  source.set("section", yaml::number(section));
  if (const auto offset = offsetAt(lookup, place)) {
    source.set(std::string{OffsetKey}, yaml::number(*offset));
  }
  return source;
}

YamlNode transportToYaml(const TransportPick& pick) {
  YamlNode transport = YamlNode::mapping();
  transport.set("entry", yaml::number(pick.entry));
  transport.set("cost", yaml::number(pick.cost));
  transport.set("hand_off", yaml::number(TransportSection));
  return transport;
}

YamlNode effectsToYaml(const std::vector<TriggerEffect>& effects) {
  YamlNode list = YamlNode::sequence();
  for (const TriggerEffect& effect : effects) {
    YamlNode entry = YamlNode::mapping();
    entry.set("trigger", yaml::number(effect.trigger));
    entry.set("set", yaml::boolean(effect.set));
    list.append(std::move(entry));
  }
  return list;
}

// Where the change sends the player: a screen and exit, or the screen a variable holds.
void setDestination(YamlNode& node, const MapChange& change, const MapName& mapName) {
  if (change.screen) {
    node.set("to", destinationToYaml(mapName, static_cast<std::uint16_t>(*change.screen),
                                     change.exit.value_or(0)));
  }
  if (change.screenVariable) {
    YamlNode teleport = YamlNode::mapping();
    teleport.set("pstat", yaml::number(*change.screenVariable));
    node.set("teleport", std::move(teleport));
  }
  if (change.arrivalSection && *change.arrivalSection != NoArrivalSection) {
    node.set("arrival_section", yaml::number(*change.arrivalSection));
  }
}

YamlNode warpToYaml(const ScriptWarp& warp, const ScriptLookup& lookup, const MapName& mapName) {
  YamlNode node = YamlNode::mapping();
  node.set("map", mapToYaml(mapName, warp.map));
  node.set("via", YamlNode::scalar(std::string{ViaNames.at(static_cast<std::size_t>(warp.via))}));
  node.set("section", yaml::number(warp.section));
  const MapChange& change = warp.change;
  setDestination(node, change, mapName);
  if (hasGuard(warp.scriptGuard)) {
    node.set("script_guard", guardToYaml(warp.scriptGuard, lookup));
  }
  if (hasGuard(change.path.guard)) {
    node.set("guard", guardToYaml(change.path.guard, lookup));
  }
  if (warp.transport) {
    node.set("transport", transportToYaml(*warp.transport));
  }
  if (!change.path.effects.empty()) {
    node.set("sets_flags", effectsToYaml(change.path.effects));
  }
  node.set("source", sourceToYaml(change.path.place, warp.section, lookup));
  return node;
}

YamlNode spawnToYaml(const MapHeadSpawn& spawn, const ScriptLookup& lookup,
                     const MapName& mapName) {
  YamlNode node = YamlNode::mapping();
  node.set("map", mapToYaml(mapName, spawn.map));
  node.set("slot", yaml::number(spawn.slot));
  node.set("species", yaml::number(spawn.species));
  node.set("autotalk", yaml::boolean(spawn.autotalk));
  if (hasGuard(spawn.guard)) {
    node.set("guard", guardToYaml(spawn.guard, lookup));
  }
  if (!spawn.sectionWrites.empty()) {
    node.set("section_writes", yaml::numbers(spawn.sectionWrites));
  }
  node.set("source", sourceToYaml(spawn.place, spawn.section, lookup));
  return node;
}

} // namespace

YamlNode scriptWarpsToYaml(const ScriptWarps& warps, const ScriptLookup& lookup,
                           const MapName& mapName) {
  YamlNode list = YamlNode::sequence();
  for (const ScriptWarp& warp : warps.warps) {
    list.append(warpToYaml(warp, lookup, mapName));
  }
  YamlNode node = YamlNode::mapping();
  node.set("warps", std::move(list));
  return node;
}

YamlNode mapHeadSpawnsToYaml(const std::vector<MapHeadSpawn>& spawns, const ScriptLookup& lookup,
                             const MapName& mapName) {
  YamlNode list = YamlNode::sequence();
  for (const MapHeadSpawn& spawn : spawns) {
    list.append(spawnToYaml(spawn, lookup, mapName));
  }
  YamlNode node = YamlNode::mapping();
  node.set("spawns", std::move(list));
  return node;
}

YamlNode newGameTriggersToYaml(const NewGameTriggers& triggers, const MapName& mapName) {
  YamlNode node = YamlNode::mapping();
  node.set("map", mapToYaml(mapName, triggers.map));
  node.set("script", yaml::number(triggers.script));
  node.set("triggers_set", yaml::numbers(triggers.set));
  if (!triggers.agreed) {
    node.set("agreed", yaml::boolean(false));
  }
  if (!triggers.unknown.empty()) {
    node.set("triggers_unknown", yaml::numbers(triggers.unknown));
  }
  if (triggers.opening) {
    const NewGameOpening& opening = *triggers.opening;
    YamlNode entry = YamlNode::mapping();
    entry.set("exit", yaml::number(opening.exit));
    entry.set("section", yaml::number(opening.section));
    entry.set("to", destinationToYaml(mapName, opening.screen, opening.screenExit));
    entry.set("sets", yaml::numbers(opening.sets));
    node.set("opening", std::move(entry));
  }
  return node;
}

} // namespace dwe::formats::script
