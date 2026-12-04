#include <dwe/assets/digimon_table.hpp>
#include <dwe/assets/map_document.hpp>
#include <dwe/core/log.hpp>
#include <dwe/localization/catalog.hpp>
#include <dwe/screens/name_keys.hpp>

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <iterator>
#include <string_view>
#include <utility>

#include "arena_view.hpp"
#include "battle_motion.hpp"
#include "field/scene/FieldParts.hpp"
#include "tournament/arena/ArenaFighters.hpp"
#include "tournament/medals/StoryTournamentParts.hpp"
#include "tournament_bracket_screen.hpp"

namespace dwe::app {
namespace {

std::string podiumOf(std::string_view arenaModel) {
  std::string podium{arenaModel};
  if (const auto at = podium.rfind("togi"); at != std::string::npos) {
    podium.replace(at, 4, "dai");
  }
  return podium;
}

std::string speciesName(const TournamentParts& parts, const std::string& id) {
  const screens::NameKeys names{parts.ports.species, nullptr, nullptr};
  return localization::tr(names.species(id));
}

} // namespace

bool startIntro(TournamentParts& parts, session::BattleRequest request, FieldFeature& scene) {
  TournamentShow& show = parts.show;
  const TournamentPorts& ports = parts.ports;
  show.request = std::move(request);
  if (!parts.arena.stage || ports.matchScreen == nullptr || ports.battleAdapter == nullptr ||
      show.request->enemies.empty()) {
    return false;
  }
  auto partner = ports.battleAdapter->partnerCombatant(*ports.session);
  if (!partner) {
    core::logWarning("[port:tournament] STD_runIntro (std_setup.c:263): {}; no intro",
                     partner.error().message);
    return false;
  }
  const session::TournamentAdapter::ArenaStage& arena = *parts.arena.stage;
  const game::battle::Combatant& rival = show.request->enemies.front();
  // STD_runIntro: each fighter starts `dist` back from where the match starts and runs in.
  const std::int32_t walk = arena.walkIn;
  const game::tournament::ArenaPoint partnerStart{.x = arena.start.partner.x + walk,
                                                  .z = arena.start.partner.z};
  const game::tournament::ArenaPoint rivalStart{.x = arena.start.rival.x - walk,
                                                .z = arena.start.rival.z};
  const game::battle::Point rivalGround = battlePointOf(rivalStart);
  if (!scene.parts().battle.stageFighters.addStageFighter(
          TournamentRivalFighter, rival.species,
          {static_cast<float>(rivalGround.x), static_cast<float>(rivalGround.z)},
          assets::yawFromOriginal(arena.rivalYaw))) {
    return false;
  }
  show.partnerName = speciesName(parts, partner->species);
  show.rivalName = speciesName(parts, rival.species);
  show.intro.emplace(
      introFighterOf(*partner, show.partnerName, partnerStart, arena.partnerYaw, walk,
                     scene.parts().battle.fighterViews.fighterModel(std::nullopt)),
      introFighterOf(rival, show.rivalName, rivalStart, arena.rivalYaw, -walk,
                     scene.parts().battle.fighterViews.fighterModel(TournamentRivalFighter)));
  show.frameSeconds = 0.0;
  show.confirm = false;
  core::logInfo("[port:tournament] STD_runIntro (std_setup.c:263): {} against {}", show.partnerName,
                show.rivalName);
  return true;
}

bool startChampion(TournamentParts& parts) {
  const TournamentPorts& ports = parts.ports;
  if (!parts.arena.stage || ports.matchScreen == nullptr || ports.battleAdapter == nullptr) {
    return false;
  }
  auto partner = ports.battleAdapter->partnerCombatant(*ports.session);
  if (!partner) {
    core::logWarning("[port:tournament] STD_initializeChampionScene (std_hud.c:1372): {}; no "
                     "champion scene",
                     partner.error().message);
    return false;
  }
  TournamentChampion& champion = parts.champion;
  champion.show.emplace(
      game::tournament::ShowBody{.height = partner->height, .radius = partner->radius});
  champion.podiumModel = podiumOf(parts.arena.stage->model);
  champion.figure = {};
  parts.show.frameSeconds = 0.0;
  core::logInfo("[port:tournament] STD_tournamentMain (std_setup.c:584): the champion scene, "
                "podium {}",
                champion.podiumModel);
  return true;
}

void championFrame(TournamentParts& parts, FieldFeature& scene) {
  TournamentChampion& champion = parts.champion;
  game::tournament::ChampionShow& show = *champion.show;
  const bool wasShown = show.podiumShown();
  show.tick(wasShown &&
            scene.parts().battle.fighterViews.fighterPlayedThrough(std::nullopt, champion.figure));
  if (!show.podiumShown()) {
    return;
  }
  if (!wasShown && parts.ports.bracket != nullptr) {
    // STD_removeBracket(2) once the screen is black, then STD_addPodiumRenderer.
    parts.ports.bracket->close();
  }
  const game::tournament::ChampionShow::Partner partner = show.partner();
  champion.figure = FighterFigure{.x = 0.0F,
                                  .z = 0.0F,
                                  .yaw = assets::yawFromOriginal(partner.yaw),
                                  .clip = partner.clip,
                                  .starts = partner.starts,
                                  .rise = static_cast<float>(-partner.y)};
  scene.parts().battle.fighters.holdFighter(std::nullopt, champion.figure);
  scene.parts().battle.fighters.runFighters(TournamentShowFrameSeconds);
  showArena(parts, scene, show.view());
  if (auto podium = assets::AssetId::parse(champion.podiumModel)) {
    const glm::vec3 at = worldOf({0, show.podiumY(), 0});
    scene.parts().maps.props.setPosedProps(
        *podium, {PropPlace{.world = glm::mat4{1.0F},
                            .joints = {glm::translate(glm::mat4{1.0F}, at)},
                            .tint = glm::vec4{1.0F}}});
  }
}

} // namespace dwe::app
