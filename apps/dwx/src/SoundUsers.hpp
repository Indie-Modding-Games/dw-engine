#pragma once

#include <CoreYaml.hpp>

#include <cstddef>
#include <string_view>

#include "SoundBankPlace.hpp"
#include "game_tables.hpp"

// The YAML that says which of the game's maps, partners, enemies and scripts use a sound bank or a
// music track (used_by).
namespace dwe::dwx::sound {

core::YamlNode usedByNode(const BankPlace& place, const GameTables& users);
std::string_view singleBankUse(std::string_view name);
core::YamlNode trackUsersNode(std::size_t font, std::size_t track, const GameTables& users);

} // namespace dwe::dwx::sound
