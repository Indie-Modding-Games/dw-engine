#pragma once

#include <EvolutionInputs.hpp>

#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "PartnerRewind.hpp"

namespace dwe::app {

struct PlayParts;

// Walk as Rookie (apps/docs/modules/apps/game.md, «Walk as Rookie»): a partner past Rookie walks
// the field as the Rookie it was in this life and shows its real form in a fight, an evolution,
// the death scene, a minigame and a co-op game. Off by default.
inline constexpr std::string_view WalkAsRookieSetting = "walk_as_rookie";

using LevelOf = std::function<game::evolution::Level(std::string_view)>;

// The Rookie a form walks as: the last Rookie of its line, when the form is past Rookie and the
// line has one; nothing otherwise (it walks as itself).
[[nodiscard]] std::optional<std::string> walkFormOf(std::string_view species,
                                                    std::span<const session::RememberedForm> line,
                                                    const LevelOf& levelOf);

class WalkAsRookie {
public:
  void setOn(bool on) { on_ = on; }
  [[nodiscard]] bool on() const { return on_; }
  // Once per frame after the partner's events: draws the partner as the form it walks as now.
  void update(PlayParts& parts);

private:
  bool on_ = false;
  bool walking_ = false;
};

} // namespace dwe::app
