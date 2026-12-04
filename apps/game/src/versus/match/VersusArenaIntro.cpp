#include <dwe/assets/asset_id.hpp>
#include <dwe/game/battle/combatant.hpp>
#include <dwe/game/battle/text_keys.hpp>
#include <dwe/localization/catalog.hpp>

#include <algorithm>

#include "arena_view.hpp"
#include "battle_motion.hpp"
#include "field/scene/FieldParts.hpp"
#include "tournament/arena/ArenaFighters.hpp"
#include "versus/match/VersusArenaState.hpp"

namespace dwe::app::versus_arena {

namespace {

// The system bank's sounds (playSound(0, n)): vs_intro.c: VS__runIntro's stats count (0x16, as
// STD_tickIntroStats), vs_combat.c: VS__combatSetup's banner (0x10) and its burst (0x11).
constexpr std::int32_t StatsCountSound = 0x16;
constexpr std::int32_t BannerSound = 0x10;
constexpr std::int32_t BurstSound = 0x11;
// VS__combatSetup: the fighters stand in clip 0x21 facing each other while the banner shows, at
// least 60 frames.
constexpr std::uint32_t BannerClip = 0x21;
constexpr std::int32_t VersusBannerFrames = 60;

} // namespace

bool presenting(const VersusArenaState& s) {
  return s.fight.shown != nullptr &&
         (s.show.phase == VersusArenaPhase::Intro || s.show.phase == VersusArenaPhase::Banner ||
          s.show.phase == VersusArenaPhase::Ending);
}

void presentFrame(VersusArenaState& s, bool confirm) {
  switch (s.show.phase) {
  case VersusArenaPhase::Intro:
    introFrame(s, confirm);
    break;
  case VersusArenaPhase::Banner:
    bannerFrame(s);
    break;
  case VersusArenaPhase::Ending:
    endFrame(s, confirm);
    break;
  case VersusArenaPhase::Fight:
  case VersusArenaPhase::Done:
    break;
  }
}

// vs_intro.c: VS__runIntro, the tournament's STD_runIntro (the versus places the fighters on every
// arena as on the first: VS__placePlayer1/2): each fighter starts `walk_in` back and runs in.
void startIntro(VersusArenaState& s, const game::battle::Battle& battle) {
  const game::battle::BattleState& state = battle.state();
  if (state.fighters.size() < 2) {
    s.show.phase = VersusArenaPhase::Fight;
    return;
  }
  const std::int32_t walk = arena(s).walkIn;
  const game::tournament::ArenaPoint partnerStart{.x = arena(s).start.partner.x + walk,
                                                  .z = arena(s).start.partner.z};
  const game::tournament::ArenaPoint rivalStart{.x = arena(s).start.rival.x - walk,
                                                .z = arena(s).start.rival.z};
  const auto introOf = [&](const game::battle::Combatant& fighter, const std::string& name,
                           game::tournament::ArenaPoint start, std::int32_t yaw,
                           std::int32_t walkIn, std::optional<std::int32_t> npc) {
    return introFighterOf(fighter, name, start, yaw, walkIn,
                          s.world.scene->parts().battle.fighterViews.fighterModel(npc));
  };
  const game::battle::Combatant& host = state.fighters[0].combatant;
  const game::battle::Combatant& guest = state.fighters[1].combatant;
  s.show.names = {speciesName(s, host.species), speciesName(s, guest.species)};
  s.show.intro.emplace(
      introOf(host, s.show.names[0], partnerStart, arena(s).partnerYaw, walk, std::nullopt),
      introOf(guest, s.show.names[1], rivalStart, arena(s).rivalYaw, -walk, VersusRivalFighter));
  s.show.phase = VersusArenaPhase::Intro;
  introFrame(s, false);
}

void introFrame(VersusArenaState& s, bool confirm) {
  s.show.intro->tick(confirm, {});
  if (const std::optional<std::int32_t> turn = s.show.intro->takeMusic(); turn && arena(s).music) {
    playSong(s, *turn == 0 ? arena(s).music->partnerIntro : arena(s).music->rivalIntro);
  }
  if (s.show.intro->counting()) {
    playSound(s, StatsCountSound);
  }
  s.fight.figures.clear();
  for (std::size_t i = 0; i < 2; ++i) {
    const game::tournament::MatchIntro::Figure& figure = s.show.intro->figure(i);
    const game::battle::Point ground = battlePointOf(figure.position);
    FighterFigure shown;
    shown.x = static_cast<float>(ground.x);
    shown.z = static_cast<float>(ground.z);
    shown.yaw = assets::yawFromOriginal(figure.yaw);
    shown.clip = figure.clip;
    shown.starts = figure.starts;
    shown.soundSlot = PartnerSoundSlot + static_cast<std::int64_t>(i);
    s.fight.figures.push_back(shown);
  }
  s.show.view = s.show.intro->view();
  showStage(s, s.show.view);
  if (!s.show.intro->done()) {
    if (s.world.matchScreen) {
      TournamentMatchView shown;
      shown.intro = TournamentMatchView::Intro{
          .name = firstLetters(s.show.names.at(s.show.intro->turn()), s.show.intro->nameShown()),
          .nameY = s.show.intro->nameY(),
          .stats = s.show.intro->stats(),
          .counted = s.show.intro->statsCounted()};
      s.world.matchScreen->show(shown);
    }
    return;
  }
  s.show.intro.reset();
  startBanner(s);
}

// vs_combat.c: VS__combatMain: playMusic(VS_MUSIC, 2), then VS__combatSetup: the banner over the
// fighters facing each other, the camera's nearest distance out by 400 a frame up to 4200 while it
// shows, back by 400 to 1000 as it bursts.
void startBanner(VersusArenaState& s) {
  if (s.world.matchScreen) {
    s.world.matchScreen->hide();
  }
  if (arena(s).music) {
    playSong(s, arena(s).music->fight);
  }
  s.show.banner.emplace(
      static_cast<std::uint32_t>(s.fight.cameraRolls.next()),
      screens::bannerPlacesOf(localization::tr(game::battle::BannerShapeTextKey)));
  s.show.banner->burstAfter(VersusBannerFrames);
  s.show.banner->skipAnger();
  playSound(s, BannerSound);
  s.show.phase = VersusArenaPhase::Banner;
  if (s.fight.shown != nullptr) {
    s.fight.figures = fighterFiguresOf(s.fight.shown->state(), PartnerSoundSlot);
    for (FighterFigure& figure : s.fight.figures) {
      figure.clip = BannerClip;
      ++figure.starts;
    }
  }
  bannerFrame(s);
}

void bannerFrame(VersusArenaState& s) {
  const screens::IntroStep before = s.show.banner->current();
  s.show.banner->step();
  if (before == screens::IntroStep::Banner &&
      s.show.banner->current() == screens::IntroStep::Burst) {
    playSound(s, BurstSound);
  }
  if (s.fight.camera && s.fight.shown != nullptr) {
    s.fight.camera->tickBanner(s.show.banner->current() == screens::IntroStep::Banner);
    s.show.view = s.fight.camera->view(fightFiguresOf(*s.fight.shown), std::nullopt);
    showStage(s, s.show.view);
  }
  if (s.show.banner->done()) {
    s.show.banner.reset();
    s.show.phase = VersusArenaPhase::Fight;
  }
}

} // namespace dwe::app::versus_arena
