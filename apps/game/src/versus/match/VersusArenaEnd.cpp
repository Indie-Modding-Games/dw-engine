#include <dwe/core/log.hpp>
#include <dwe/render/map_camera.hpp>

#include "arena_letters.hpp"
#include "arena_lighting.hpp"
#include "arena_view.hpp"
#include "battle_motion.hpp"
#include "versus/match/VersusArenaState.hpp"

namespace dwe::app::versus_arena {

namespace {

// VS__deinitializeCombat: the winner plays clip 0x2a, again each time it ends, for 140 frames
// (playMusic(VS_MUSIC, 3)); then 20 frames more without the HUD.
constexpr std::uint32_t WinnerPoseClip = 0x2a;
constexpr std::int32_t WinnerPoseFrames = 140;
constexpr std::int32_t TailFrames = 20;
// VS_playVersusIntroSequence: the series' winner's letters start at frame 0x3c
// (VS_setVersusModelSceneTimer), a drawn series' at -10.
constexpr std::int32_t FinalLettersFrame = 0x3c;
constexpr std::int32_t FinalDrawFrame = -10;

} // namespace

void startLetters(VersusArenaState& s, std::optional<std::size_t> winner) {
  if (!winner) {
    // VS__deinitializeCombat: a draw stops the song and shows the drawn letters.
    s.show.drawLetters.emplace(game::tournament::MatchEnding::Drawn, s.fight.cameraRolls);
    if (s.world.music) {
      s.world.music->stopSong();
    }
    core::logInfo("versus: the battle is drawn: its letters");
    return;
  }
  s.show.letters.emplace(*winner);
  const std::size_t loser = 1 - *winner;
  s.show.endCamera.emplace(s.show.standing.at(*winner), s.show.bodies.at(*winner),
                           s.show.standing.at(loser), s.show.bodies.at(loser), s.fight.cameraRolls);
  core::logInfo("versus: {} wins the battle: its letters", *winner == 0 ? "1P" : "2P");
}

// vs_combat.c: VS__checkEndCondition (VS__tickBattleResultScreen at time up) and
// VS__deinitializeCombat: the time-up box, then the letters with the winner's pose for 140 frames
// and playMusic(VS_MUSIC, 3) (or the drawn letters until they are in), then 20 frames.
void endFrame(VersusArenaState& s, bool confirm) {
  ++s.show.endFrames;
  switch (s.show.endStep) {
  case VersusArenaEndStep::TimeUp:
    timeUpFrame(s, confirm);
    break;
  case VersusArenaEndStep::Letters:
    if (s.show.endFrames == 1 && s.show.winner) {
      startWinnerPose(s);
    }
    if (s.show.winner && *s.show.winner < s.fight.figures.size()) {
      FighterFigure& figure = s.fight.figures.at(*s.show.winner);
      const auto frame = static_cast<std::size_t>(s.show.endFrames - 1);
      const bool restart = figure.clip != WinnerPoseClip ||
                           (s.show.poseLength > 0 && frame % s.show.poseLength == 0);
      figure.clip = WinnerPoseClip;
      figure.starts += restart ? 1 : 0;
    }
    if (s.show.winner ? s.show.endFrames >= WinnerPoseFrames
                      : (!s.show.drawLetters || s.show.drawLetters->finished())) {
      s.show.endStep = VersusArenaEndStep::Tail;
      s.show.endFrames = 0;
    }
    break;
  case VersusArenaEndStep::Tail:
    if (s.show.endFrames >= TailFrames) {
      s.show.phase = VersusArenaPhase::Done;
      s.show.letters.reset();
      s.show.drawLetters.reset();
      s.show.endCamera.reset();
    }
    break;
  }
  if (s.show.letters) {
    s.show.letters->tick();
  }
  if (s.show.drawLetters) {
    s.show.drawLetters->tick();
  }
  if (s.show.endCamera) {
    s.show.endCamera->tick();
    s.show.view = s.show.endCamera->view(s.show.standing.at(loserShown(s)), std::nullopt);
  }
  // VS_tickFrame: the objects run on through the end, the moves' effects among them.
  if (s.fight.effects && s.fight.shown != nullptr) {
    s.fight.effects->frame({}, s.fight.shown->moves());
    ++s.fight.effectFrames;
    showBattleEffects(*s.world.scene, &*s.fight.effects, false, s.fight.effectFrames);
  }
  showStage(s, s.show.view);
}

void timeUpFrame(VersusArenaState& s, bool confirm) {
  if (!s.show.timeUp) {
    s.show.timeUp.emplace(!s.show.winner.has_value());
  }
  s.show.timeUp->tick(confirm);
  if (s.world.matchScreen) {
    TournamentMatchView shown;
    shown.timeUp = TournamentMatchView::TimeUp{.box = s.show.timeUp->boxShown(),
                                               .partner = s.show.names[0],
                                               .rival = s.show.names[1],
                                               .dealt = s.show.lost[1],
                                               .taken = s.show.lost[0]};
    s.world.matchScreen->show(shown);
  }
  if (!s.show.timeUp->done()) {
    return;
  }
  s.show.timeUp.reset();
  if (s.world.matchScreen) {
    s.world.matchScreen->hide();
  }
  startLetters(s, s.show.winner);
  s.show.endStep = VersusArenaEndStep::Letters;
  s.show.endFrames = 0;
}

// The winner's song and its clip 0x2a, whose length the model's clips give.
void startWinnerPose(VersusArenaState& s) {
  if (arena(s).music) {
    playSong(s, arena(s).music->won);
  }
  s.show.poseLength = 0;
  const std::optional<std::int32_t> npc =
      *s.show.winner == 0 ? std::nullopt : std::optional<std::int32_t>{VersusRivalFighter};
  if (const assets::ModelData* model = s.world.scene->fighterModel(npc)) {
    const game::battle::FighterClips clips = battleClipsOf(*model);
    if (const auto found = clips.find(static_cast<std::int32_t>(WinnerPoseClip));
        found != clips.end()) {
      s.show.poseLength = found->second.length();
    }
  }
}

void showScore(VersusArenaState& s, bool shown, bool last, std::optional<std::size_t> winner) {
  s.show.scoring = shown;
  s.show.finalLetters.reset();
  s.show.finalDraw.reset();
  if (s.world.matchScreen) {
    s.world.matchScreen->hide();
  }
  if (shown) {
    // The score screen hides the arena and its fighters; the next battle shows them again.
    s.world.scene->clearStageFighters();
    s.world.drawn[1].clear();
    s.fight.figures.clear();
    s.show.letterSeconds = 0.0;
  }
  if (shown && last) {
    if (winner) {
      s.show.finalLetters.emplace(*winner);
      s.show.finalLetters->setFrame(FinalLettersFrame);
    } else {
      s.show.finalDraw.emplace(game::tournament::MatchEnding::Drawn, s.fight.cameraRolls);
      s.show.finalDraw->setFrame(FinalDrawFrame);
    }
  }
  showStage(s, s.show.view);
}

void addSettings(const VersusArenaState& s, screens::ScreenSettings& out) {
  std::string_view show;
  if (s.show.scoring) {
    show = "score";
  } else if (s.fight.shown != nullptr) {
    switch (s.show.phase) {
    case VersusArenaPhase::Intro:
      show = "intro";
      break;
    case VersusArenaPhase::Banner:
      show = "banner";
      break;
    case VersusArenaPhase::Fight:
      show = "fight";
      break;
    case VersusArenaPhase::Ending:
      show = s.show.endStep == VersusArenaEndStep::Tail ? "tail" : "ending";
      break;
    case VersusArenaPhase::Done:
      show = "tail";
      break;
    }
  }
  out.push_back({.name = "versus.show", .value = std::string{show}});
  const screens::ScreenSettings banner = screens::settingsOf(
      s.show.banner ? screens::battleIntroViewOf(*s.show.banner, {}) : screens::BattleIntroView{},
      0);
  out.insert(out.end(), banner.begin(), banner.end());
}

void showLetters(VersusArenaState& s, const game::tournament::ShowView& view) {
  const std::array<LetterModel, 2> models{VersusWinModel, DrawLetters};
  std::optional<game::tournament::LetterScene> letters;
  LetterModel shown{};
  if (s.show.scoring && s.show.finalLetters) {
    letters = s.show.finalLetters->scene();
    shown = VersusWinModel;
  } else if (s.show.scoring && s.show.finalDraw) {
    letters = s.show.finalDraw->scene();
    shown = DrawLetters;
  } else if (!s.show.scoring && s.show.letters) {
    letters = s.show.letters->scene();
    shown = VersusWinModel;
  } else if (!s.show.scoring && s.show.drawLetters) {
    letters = s.show.drawLetters->scene();
    shown = DrawLetters;
  }
  showLetterModel(*s.world.scene, models, shown, letters, view);
}

void showStage(VersusArenaState& s, const game::tournament::ShowView& view) {
  FieldStage stage;
  stage.sceneryHidden = true;
  stage.view =
      render::MapCameraDesc{.eye = worldOf(view.eye),
                            .target = worldOf(view.target),
                            .focalLength = static_cast<float>(view.projection),
                            .backgroundSize = render::OriginalScreenSize * ArenaBackgroundScale};
  // Over the score screen only the series' winner's letters show, on black.
  if (!s.show.scoring) {
    stage.shownProps = {arena(s).model};
  }
  if (s.show.scoring ? s.show.finalLetters.has_value() : s.show.letters.has_value()) {
    stage.shownProps.emplace_back(VersusWinModel.model);
  }
  if (s.show.scoring ? s.show.finalDraw.has_value() : s.show.drawLetters.has_value()) {
    stage.shownProps.emplace_back(DrawLetters.model);
  }
  stage.partnerHidden = s.show.scoring;
  stage.ground = arena(s).collision;
  stage.lighting = arenaLighting();
  s.world.scene->setStage(stage);
  showLetters(s, view);
}

} // namespace dwe::app::versus_arena
