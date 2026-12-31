#pragma once

#include <CardDuelFigures.hpp>
#include <CoreMath.hpp>
#include <YamlReader.hpp>

#include <vector>

namespace dwe::game::card_duel {

// A sequence of three numbers.
glm::vec3 readVec3(assets::YamlReader& reader, const core::YamlNode& node);
// The number at a key a mapping may leave out.
float readNumberOr(assets::YamlReader& reader, const core::YamlNode& mapping, std::string_view key,
                   float otherwise);

// A `do:` line.
FigureNote readNote(assets::YamlReader& reader, const core::YamlNode& node);
// The moments of a creature, by name: a list of notes, {lead, notes}, or a list of lists of notes.
FigureMoments readMoments(assets::YamlReader& reader, const core::YamlNode& node);

} // namespace dwe::game::card_duel
