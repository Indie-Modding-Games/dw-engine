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

std::int32_t letterCount(std::string_view text) {
  return static_cast<std::int32_t>(std::ranges::count_if(
      text, [](char c) { return (static_cast<unsigned char>(c) & 0xC0U) != 0x80U; }));
}

std::string speciesName(const TournamentParts& parts, const std::string& id) {
  const screens::NameKeys names{parts.ports.species, nullptr, nullptr};
  return localization::tr(names.species(id));
}

// The pose at the end of the run: the clip of its first technique (stats.base.moves[0]).
std::optional<std::uint32_t> poseClipOf(const game::battle::Combatant& fighter) {
  if (!fighter.moves.front()) {
    return std::nullopt;
  }
  const auto& list = fighter.speciesMoves;
  const auto found = std::ranges::find(list, fighter.moves.front());
  if (found == list.end()) {
    return std::nullopt;
  }
  return static_cast<std::uint32_t>(game::battle::FirstMoveAnimation +
                                    std::distance(list.begin(), found));
}

// An intro's fighter starting at `start`, `walkIn` back from where the match starts.
game::tournament::IntroFighter introOf(const game::battle::Combatant& fighter,
                                       const std::string& name, game::tournament::ArenaPoint start,
                                       std::int32_t yaw, std::int32_t walkIn,
                                       const assets::ModelData* model) {
  game::tournament::IntroFighter out{.start = start,
                                     .yaw = yaw,
                                     .walkIn = walkIn,
                                     .body = {.height = fighter.height, .radius = fighter.radius},
                                     .nameLength = letterCount(name),
                                     .stats = {fighter.hp, fighter.mp, fighter.stats.offense,
                                               fighter.stats.defense, fighter.stats.speed,
                                               fighter.stats.brain},
                                     .poseClip = poseClipOf(fighter),
                                     .clips = {}};
  if (model != nullptr) {
    out.clips = battleClipsOf(*model);
  }
  return out;
}

} // namespace

bool startIntro(TournamentParts& parts, session::BattleRequest request, FieldScene& scene) {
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
  if (!scene.addStageFighter(TournamentRivalFighter, rival.species,
                             {static_cast<float>(rivalGround.x), static_cast<float>(rivalGround.z)},
                             assets::yawFromOriginal(arena.rivalYaw))) {
    return false;
  }
  show.partnerName = speciesName(parts, partner->species);
  show.rivalName = speciesName(parts, rival.species);
  show.intro.emplace(introOf(*partner, show.partnerName, partnerStart, arena.partnerYaw, walk,
                             scene.fighterModel(std::nullopt)),
                     introOf(rival, show.rivalName, rivalStart, arena.rivalYaw, -walk,
                             scene.fighterModel(TournamentRivalFighter)));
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

void championFrame(TournamentParts& parts, FieldScene& scene) {
  TournamentChampion& champion = parts.champion;
  game::tournament::ChampionShow& show = *champion.show;
  const bool wasShown = show.podiumShown();
  show.tick(wasShown && scene.fighterPlayedThrough(std::nullopt, champion.figure));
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
  scene.holdFighter(std::nullopt, champion.figure);
  scene.runFighters(TournamentShowFrameSeconds);
  showArena(parts, scene, show.view());
  if (auto podium = assets::AssetId::parse(champion.podiumModel)) {
    const glm::vec3 at = worldOf({0, show.podiumY(), 0});
    scene.setPosedProps(*podium,
                        {FieldScene::PropPlace{.world = glm::mat4{1.0F},
                                               .joints = {glm::translate(glm::mat4{1.0F}, at)},
                                               .tint = glm::vec4{1.0F}}});
  }
}

} // namespace dwe::app
