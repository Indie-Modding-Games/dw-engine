#include "present/PlayerSpecies.hpp"

#include <dwe/assets/digimon_table.hpp>
#include <dwe/core/log.hpp>
#include <dwe/game/field/rules.hpp>

#include <format>
#include <string_view>

namespace dwe::app {

std::optional<std::string> playerSpecies(const assets::VirtualFileSystem& files) {
  constexpr std::string_view ModelLeaf = "/model";
  const auto rules = game::field::loadFieldRules(files);
  if (!rules) {
    core::logWarning("Player species: {}", rules.error().message);
    return std::nullopt;
  }
  const std::string_view model = rules->player.model;
  const std::string prefix = std::format("{}/", assets::SpeciesFolder);
  if (!model.starts_with(prefix) || !model.ends_with(ModelLeaf) ||
      model.size() <= prefix.size() + ModelLeaf.size()) {
    return std::nullopt;
  }
  return std::string{model.substr(prefix.size(), model.size() - prefix.size() - ModelLeaf.size())};
}

} // namespace dwe::app
