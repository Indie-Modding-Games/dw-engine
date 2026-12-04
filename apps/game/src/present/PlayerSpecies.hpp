#pragma once

#include <dwe/assets/virtual_file_system.hpp>

#include <optional>
#include <string>

namespace dwe::app {

// The species whose model the player walks with (field/rules.yaml `player.model`,
// `digimon/<id>/model`): the portraits show its id's model and placement. Nothing when the rules
// cannot be read or name another kind of model.
[[nodiscard]] std::optional<std::string> playerSpecies(const assets::VirtualFileSystem& files);

} // namespace dwe::app
