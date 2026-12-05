#include <BattleAdapter.hpp>
#include <BattleMoves.hpp>
#include <BattleState.hpp>
#include <CoopProtocol.hpp>
#include <CoreError.hpp>
#include <Field.hpp>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "battle/BattlePoint.hpp"
#include "battle/screen/BattleScreen.hpp"
#include "battle_ground.hpp"
#include "battle_trigger.hpp"
#include "boss_arrival_scene.hpp"
#include "chart_requirements.hpp"
#include "coop/trades/BulkTrades.hpp"
#include "curling/match/CurlingScreen.hpp"
#include "field/FieldFeature.hpp"
#include "field/scene/FieldParts.hpp"
#include "field_care.hpp"
#include "field_story_props.hpp"
#include "fishing/fishing/FishingScreen.hpp"
#include "gym/training/GymScreen.hpp"
#include "inventory/field_items/FieldItemsScreen.hpp"
#include "jukebox/music/JukeboxScreen.hpp"
#include "play/RulesetSpecies.hpp"
#include "play/session/PlayChoices.hpp"
#include "play/session/PlayContext.hpp"
#include "play/session/PlayCoopApi.hpp"
#include "play/session/PlayHudMarks.hpp"
#include "play/session/PlayParts.hpp"
#include "play/session/PlayQueries.hpp"
#include "session_start.hpp"
#include "sleep/sleep/SleepScreen.hpp"
#include "story/scenes/StoryFieldLink.hpp"
#include "story/text/StoryTextbox.hpp"
#include "tournament/bracket/TournamentScheduleScreen.hpp"
#include "world_map_screen.hpp"

namespace dwe::app {

bool PlayCoopBattles::coopBattleBlocked() const {
  // A partner on a gym course is busy too: it trains on until its session ends (#365).
  return parts_.scenes.battleScreen.active() || playing::screenStops(parts_) ||
         playing::storyBusy(parts_) || parts_.menus.gymScreen.active() ||
         parts_.story.sleepScreen.active() ||
         parts_.core.scene->field().transition().mapChangePending();
}

core::Result<void> PlayCoopBattles::startVisitorBattle(game::field::PlayerId owner,
                                                       const std::vector<std::int32_t>& npcs,
                                                       session::VisitingPartner visitor,
                                                       bool fixedFight, bool predefined) {
  if (parts_.core.species.table() == nullptr) {
    return core::fail("no species table for the battle");
  }
  const game::field::Field& field = parts_.core.scene->field();
  const auto standing = parts_.core.scene->parts().coop.coopViews.coopStandingOf(owner);
  if (!standing) {
    return core::fail("the guest or its partner is not in this field");
  }
  const std::vector<std::size_t> slots = enemiesOnField(field, npcs, fixedFight || predefined);
  if (slots.empty()) {
    return core::fail("no enemy of the map's NPCs");
  }
  auto battle = mapBattleRequest(field, parts_.core.scene->queries().map(),
                                 *parts_.core.species.table(), slots);
  if (!battle) {
    return std::unexpected{battle.error()};
  }
  battle->request.tamer = battlePointOf(standing->player);
  battle->request.partner = battlePointOf(standing->partner);
  battle->request.predefined = predefined;
  battle->request.visitor = std::move(visitor);
  parts_.core.scene->parts().battle.fighters.setBattlePartner(owner);
  parts_.scenes.battleScreen.coop().setVisitorOwner(owner);
  auto started = parts_.scenes.battleScreen.start(std::move(battle->request),
                                                  std::move(battle->enemyNpcs), fixedFight);
  if (!started) {
    parts_.core.scene->parts().battle.fighters.setBattlePartner(std::nullopt);
  }
  return started;
}

session::VisitingPartner PlayCoopBattles::coopFighter() const {
  return parts_.core.game.systems.raising.battle->fighters().visitorOf(*parts_.core.game.session);
}

std::optional<game::battle::Fighter> PlayCoopBattles::coopBattleFighter() const {
  if (parts_.core.game.systems.raising.battle == nullptr) {
    return std::nullopt;
  }
  auto combatant =
      parts_.core.game.systems.raising.battle->fighters().visitingCombatant(coopFighter());
  if (!combatant) {
    return std::nullopt;
  }
  game::battle::Fighter fighter;
  fighter.combatant = std::move(*combatant);
  const game::battle::MoveCatalog& catalog =
      parts_.core.game.systems.raising.battle->tables().catalog();
  for (std::size_t slot = 0; slot < fighter.moves.size(); ++slot) {
    if (const auto& id = fighter.combatant.moves.at(slot)) {
      fighter.moves.at(slot) = catalog.find(*id);
    }
  }
  return fighter;
}

game::story::SoundPort* PlayCoopBattles::coopSound() {
  return parts_.core.game.session->audio().sound();
}

const game::battle::EffectRules* PlayCoopBattles::coopEffectRules() const {
  return parts_.core.game.systems.raising.battle != nullptr
             ? &parts_.core.game.systems.raising.battle->tables().rules().effects
             : nullptr;
}

core::Result<void> PlayCoopBattles::applyCoopSpoils(const game::battle::BattleResult& result) {
  if (parts_.core.game.systems.raising.battle == nullptr) {
    return core::fail("no battles in this game");
  }
  auto finished =
      parts_.core.game.systems.raising.battle->finish(*parts_.core.game.session, result);
  if (!finished) {
    return std::unexpected{finished.error()};
  }
  return {};
}

void PlayCoopBattles::useCoopBattleSounds(std::span<const std::string> enemies,
                                          std::span<const std::string> partners) {
  if (!enemies.empty()) {
    parts_.core.game.session->audio().useEnemySounds(enemies);
  }
  parts_.core.game.session->audio().useAllySounds(partners);
}

core::Result<void> PlayCoopBattles::startDuelBattle(std::optional<DuelFighter> visitor,
                                                    DuelFighter rival) {
  const game::field::Field& field = parts_.core.scene->field();
  const auto body = visitor ? field.actors().guests().player(visitor->owner)
                            : std::optional{field.actors().host().state()};
  const auto partner = visitor ? field.actors().guests().partner(visitor->owner)
                               : std::optional{field.actors().partner().state()};
  const auto rivalPartner = field.actors().guests().partner(rival.owner);
  if (!body || !partner || !rivalPartner) {
    return core::fail("a duelist or its partner is not in this field");
  }
  session::BattleRequest request;
  request.map = field.terrain().mapId();
  request.tamer = battlePointOf(body->position);
  request.partner = battlePointOf(partner->position);
  request.kind = game::battle::BattleKind::Versus;
  request.timeLimit = game::coop::DuelSeconds;
  request.duel = session::BattleDuel{.rival = std::move(rival.partner),
                                     .position = battlePointOf(rivalPartner->position),
                                     .owner = static_cast<std::uint8_t>(rival.owner)};
  if (visitor) {
    request.visitor = std::move(visitor->partner);
    parts_.core.scene->parts().battle.fighters.setBattlePartner(visitor->owner);
    parts_.scenes.battleScreen.coop().setVisitorOwner(visitor->owner);
  }
  parts_.scenes.battleScreen.coop().setCoopAllies({});
  auto started = parts_.scenes.battleScreen.start(std::move(request), {}, false);
  if (!started) {
    parts_.core.scene->parts().battle.fighters.setBattlePartner(std::nullopt);
  }
  return started;
}

} // namespace dwe::app
