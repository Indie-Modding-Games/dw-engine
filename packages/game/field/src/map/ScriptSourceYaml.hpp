#pragma once

#include <CoreYaml.hpp>
#include <YamlReader.hpp>

#include <string>

namespace dwe::game::field {

// Where a rule of field/script_warps or field/npc_spawns comes from in the original's scripts, read
// from the `source` mapping of item: "script 178, section 51, offset 0x0120" (the offset is
// optional). Empty when the mapping is wrong.
std::string readScriptSource(assets::YamlReader& reader, const core::YamlNode& item);

} // namespace dwe::game::field
