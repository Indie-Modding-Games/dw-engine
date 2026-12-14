#include <CoreLog.hpp>
#include <FieldParts.hpp>
#include <MapCamera.hpp>
#include <MapDocument.hpp>
#include <PlaceCommand.hpp>

#include <string_view>
#include <utility>

#include "arena_letters.hpp"
#include "arena_lighting.hpp"
#include "arena_view.hpp"
#include "tournament/medals/StoryTournamentParts.hpp"
#include "tournament_bracket_screen.hpp"
#include "tournament_match_screen.hpp"

namespace dwe::app {
namespace {

void placeCharacter(FieldFeature& scene, Placement::Who who, glm::vec2 ground, float yaw) {
  scene.parts().actors.mapNpcActors.place(
      Placement{.who = who, .npc = 0, .ground = ground, .yaw = yaw, .clip = {}});
}

// The arena's stage seen from `eye` toward `target`.
FieldStage arenaStage(const TournamentParts& parts, glm::vec3 eye, glm::vec3 target,
                      float projection) {
  const session::TournamentAdapter::ArenaStage& arena = *parts.arena.stage;
  FieldStage stage;
  stage.sceneryHidden = true;
  stage.view =
      render::MapCameraDesc{.eye = eye,
                            .target = target,
                            .focalLength = projection,
                            .backgroundSize = render::OriginalScreenSize * ArenaBackgroundScale};
  stage.shownProps = {arena.model};
  return stage;
}

} // namespace

void enterArena(TournamentParts& parts, FieldFeature& scene) {
  TournamentArena& arena = parts.arena;
  arena.stage.reset();
  auto found = parts.ports.tournament->tables().arenas().arenaStage(
      scene.field().terrain().mapId(), parts.ports.tournament->run().arenaModel());
  if (!found) {
    core::logWarning("[port:tournament] STD_initializeTournament (std_setup.c:243): {}; the cup "
                     "is fought on the map",
                     found.error().message);
    return;
  }
  arena.stage = std::move(*found);
  arena.playerBefore = scene.field().actors().host().state();
  arena.partnerBefore = scene.field().actors().partner().state();
  auto model = assets::AssetId::parse(arena.stage->model);
  if (model) {
    scene.parts().maps.props.setProps(*model, {glm::mat4{1.0F}});
  }
  // removeMapEntities, ENTITY_TABLE[0]->isOnScreen = 0: the map's characters are gone and the
  // player hidden; it waits where the partner starts, so the partner does not wander off between
  // the matches.
  const game::battle::Point partner = battlePointOf(arena.stage->start.partner);
  const glm::vec2 ground{static_cast<float>(partner.x), static_cast<float>(partner.z)};
  const float yaw = assets::yawFromOriginal(arena.stage->partnerYaw);
  placeCharacter(scene, Placement::Who::Player, ground, yaw);
  placeCharacter(scene, Placement::Who::Partner, ground, yaw);
  // STD_initializeTournament: STD_initializeCamera, then STD_setVSPhase(10): the arena turns.
  parts.show.turnCamera = {};
  showArena(parts, scene, parts.show.turnCamera.view());
}

void leaveArena(TournamentParts& parts, FieldFeature& scene) {
  TournamentArena& arena = parts.arena;
  scene.parts().battle.stageFighters.clearStageFighters();
  if (!arena.stage) {
    return;
  }
  scene.setStage({});
  if (auto model = assets::AssetId::parse(arena.stage->model)) {
    scene.parts().maps.props.setProps(*model, {});
  }
  // STD_deinitializeTournament, reinitializeAfterTournament: the map as it was.
  placeCharacter(scene, Placement::Who::Player,
                 {arena.playerBefore.position.x, arena.playerBefore.position.z},
                 arena.playerBefore.yaw);
  placeCharacter(scene, Placement::Who::Partner,
                 {arena.partnerBefore.position.x, arena.partnerBefore.position.z},
                 arena.partnerBefore.yaw);
  arena.stage.reset();
}

void showArena(TournamentParts& parts, FieldFeature& scene, game::tournament::ArenaPoint partner,
               game::tournament::ArenaPoint rival) {
  const session::TournamentAdapter::ArenaStage& arena = *parts.arena.stage;
  const game::tournament::ArenaView view =
      game::tournament::arenaView(arena.camera, partner, rival);
  FieldStage stage = arenaStage(parts, worldOf(view.eye), worldOf(view.target),
                                static_cast<float>(arena.camera.projection));
  stage.ground = arena.collision;
  stage.lighting = arenaLighting();
  // STD_addBracket, STD_addBracketIntro: the partner is off the map while the board shows.
  stage.partnerHidden = parts.ports.bracket != nullptr && parts.ports.bracket->playing();
  scene.setStage(stage);
}

void showArena(TournamentParts& parts, FieldFeature& scene,
               const game::tournament::ShowView& view) {
  FieldStage stage = arenaStage(parts, worldOf(view.eye), worldOf(view.target),
                                static_cast<float>(view.projection));
  if (parts.show.letters) {
    stage.shownProps.push_back(parts.show.lettersModel);
  }
  if (parts.champion.show) {
    stage.shownProps.push_back(parts.champion.podiumModel);
    stage.shownProps.emplace_back(ChampionLetters.model);
  }
  stage.ground = parts.arena.stage->collision;
  stage.lighting = arenaLighting();
  stage.partnerHidden = parts.ports.bracket != nullptr && parts.ports.bracket->playing();
  scene.setStage(stage);
  showLetters(parts, scene, view);
}

void showLetters(TournamentParts& parts, FieldFeature& scene,
                 const game::tournament::ShowView& view) {
  // Which letters show: a match's end's or the champion's title; the others' models pose nothing.
  std::optional<game::tournament::LetterScene> letters;
  std::string_view shownModel;
  std::size_t objects = 0;
  const TournamentShow& show = parts.show;
  if (parts.champion.show && parts.champion.show->podiumShown()) {
    letters = parts.champion.show->letters();
    shownModel = ChampionLetters.model;
    objects = ChampionLetters.objects;
  } else if (show.letters) {
    letters = show.letters->scene();
    shownModel = show.lettersModel;
    objects = show.lettersModel == DrawLetters.model ? DrawLetters.objects : WinLoseLetters.objects;
  }
  const std::array<LetterModel, 3> models{WinLoseLetters, DrawLetters, ChampionLetters};
  showLetterModel(scene, models, LetterModel{.model = shownModel, .objects = objects}, letters,
                  view);
}

void clearShow(TournamentParts& parts, FieldFeature& scene) {
  TournamentShow& show = parts.show;
  if (!show.letters && !show.endCamera && !show.camera && !show.timeUp && !show.view) {
    return;
  }
  show.letters.reset();
  show.endCamera.reset();
  show.camera.reset();
  show.timeUp.reset();
  show.view.reset();
  show.seen.reset();
  show.timeUpDone = false;
  showLetters(parts, scene, {});
  if (parts.ports.matchScreen != nullptr) {
    parts.ports.matchScreen->hide();
  }
}

} // namespace dwe::app
