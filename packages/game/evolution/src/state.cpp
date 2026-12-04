#include <dwe/assets/yaml_reader.hpp>
#include <dwe/game/evolution/messages.hpp>
#include <dwe/game/evolution/state.hpp>
#include <dwe/game/evolution/tables.hpp>

#include <string>
#include <utility>

namespace dwe::game::evolution {

namespace {

using assets::YamlReader;
using core::YamlNode;

constexpr std::string_view RaisedKey = "raised";

bool isInstalledSpecies(std::string_view id) {
  return id.find(':') != std::string_view::npos;
}

void readForm(YamlReader& reader, const YamlNode& node, const EvolutionTables& tables,
              EvolutionState& state) {
  const std::string id = reader.text(node);
  if (!reader.ok()) {
    return;
  }
  if (const auto species = tables.find(id)) {
    state.raised.insert(*species);
  } else if (isInstalledSpecies(id)) {
    state.absent.insert(id);
  } else {
    reader.fail(node, messages::formatMessage(messages::UnknownForm, messages::StateText, id));
  }
}

} // namespace

void recordEvolution(EvolutionState& state, const EvolutionResult& result) {
  state.raised.insert(result.target);
}

core::Result<YamlNode> toYaml(const EvolutionState& state, const EvolutionTables& tables) {
  YamlNode node = YamlNode::mapping();
  YamlNode raised = YamlNode::sequence();
  for (const Species species : state.raised) {
    const std::string_view id = tables.idOf(species);
    if (id.empty()) {
      return core::fail(
          messages::formatMessage(messages::UnknownForm, messages::StateText, species));
    }
    raised.append(YamlNode::scalar(std::string{id}));
  }
  for (const std::string& id : state.absent) {
    raised.append(YamlNode::scalar(id));
  }
  node.set(std::string{RaisedKey}, std::move(raised));
  return node;
}

core::Result<EvolutionState> fromYaml(const YamlNode& node, const EvolutionTables& tables) {
  YamlReader reader;
  if (!reader.expectKeys(node, messages::StateText, {RaisedKey})) {
    return std::unexpected{reader.error(messages::StateText)};
  }
  EvolutionState state;
  for (const YamlNode& item : reader.sequence(reader.field(node, RaisedKey), RaisedKey)) {
    readForm(reader, item, tables, state);
  }
  return reader.finish(std::move(state), messages::StateText);
}

} // namespace dwe::game::evolution
