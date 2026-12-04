#pragma once

#include <dwe/game/battle/battle.hpp>
#include <dwe/game/coop/battle.hpp>
#include <dwe/game/coop/protocol.hpp>
#include <dwe/game/story/story_battle.hpp>
#include <dwe/session/battle_adapter.hpp>

#include <string>

namespace dwe::app {

// The battle's outcome as the protocol and the story say it.
[[nodiscard]] game::coop::BattleOutcome coopOutcomeOf(game::battle::Outcome outcome);
[[nodiscard]] game::story::BattleOutcome storyOutcomeOf(game::coop::BattleOutcome outcome);
// What a visitor's battle left its partner, to send back to its game, and that again as the
// result the guest's own game takes (no bits nor drops: those stay in the host's world).
[[nodiscard]] game::coop::BattleSpoils spoilsOf(const game::battle::BattleResult& result);
[[nodiscard]] game::battle::BattleResult resultOf(const game::coop::BattleSpoils& spoils,
                                                  game::coop::BattleOutcome outcome,
                                                  std::string partnerSpecies);
// A partner as it travels to the game that runs the battle, and back as that game's visitor.
[[nodiscard]] game::coop::BattleFighterProfile profileOf(const session::VisitingPartner& partner);
[[nodiscard]] session::VisitingPartner visitorOf(const game::coop::BattleFighterProfile& profile);

} // namespace dwe::app
