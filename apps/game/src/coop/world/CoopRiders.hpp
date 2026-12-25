#pragma once

#include <CoopProtocol.hpp>
#include <Field.hpp>

#include <cstdint>
#include <string>
#include <string_view>

// Who sits on the figures in a shared game, as the host settles it: a seat belongs to the first
// player whose state it took there, by the map the figure belongs to.
namespace dwe::app {

struct CoopHostWorldState;

// The map the figures of a map belong to, by what the host's game and its guests' asks said of it.
[[nodiscard]] const std::string& coopFiguresMapOn(const CoopHostWorldState& s,
                                                  const std::string& mapId);
// Whether somebody other than `who` sits on a figure of that map, the host's own player included.
[[nodiscard]] bool coopRiddenByOther(const CoopHostWorldState& s, game::coop::PlayerId who,
                                     std::string_view figuresMap, std::int32_t figure);
// The host's own ride for the guests' states to come, and the guests' in its field.
void shareCoopRiders(CoopHostWorldState& s, game::field::Field& field);

} // namespace dwe::app
