#include <dwe/assets/asset_id.hpp>
#include <dwe/assets/digimon_table.hpp>
#include <dwe/assets/map_document.hpp>
#include <dwe/core/error.hpp>
#include <dwe/core/log.hpp>
#include <dwe/core/message.hpp>
#include <dwe/core/yaml.hpp>
#include <dwe/game/battle/battle.hpp>
#include <dwe/game/battle/player_retreat.hpp>
#include <dwe/game/battle/text_keys.hpp>
#include <dwe/game/coop/protocol.hpp>
#include <dwe/game/inventory/use.hpp>
#include <dwe/game/story/story_ports.hpp>
#include <dwe/localization/catalog.hpp>
#include <dwe/render/map_camera.hpp>
#include <dwe/screens/bag_view.hpp>
#include <dwe/screens/battle_intro.hpp>
#include <dwe/screens/battle_view.hpp>
#include <dwe/screens/command_menu.hpp>
#include <dwe/screens/command_shout.hpp>
#include <dwe/screens/damage_numbers.hpp>
#include <dwe/screens/death_countdown.hpp>
#include <dwe/screens/enemy_hp_bars.hpp>
#include <dwe/screens/finisher_gauge.hpp>
#include <dwe/screens/partner_bars.hpp>
#include <dwe/screens/stun_signs.hpp>
#include <dwe/session/battle_adapter.hpp>
#include <dwe/session/battle_effects.hpp>
#include <dwe/session/field_items_adapter.hpp>
#include <dwe/session/game_session.hpp>
#include <dwe/session/inventory_adapter.hpp>
#include <dwe/session/session_music.hpp>
#include <dwe/ui/ui.hpp>

#include <glm/common.hpp>

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <variant>
#include <vector>

#include "bag_slots.hpp"
#include "battle/screen/BattleScreenSteps.hpp"
#include "battle_scene_view.hpp"
#include "battle_trigger.hpp"
#include "core/ui/Messages.hpp"
#include "field/FieldFeature.hpp"
#include "field/scene/FieldParts.hpp"
#include "partner/menu/PartnerMenu.hpp"
#include "play/PlayEvents.hpp"

namespace dwe::app {

namespace {

// battle_main.c: BTL_handleVictorySequence: the fanfare as the victory starts, then, at least 0x29
// battle frames on (while the map's sounds load), the sound of the victory poses; both in slot 0.
constexpr std::int64_t VictorySound = 0x15;
constexpr std::int64_t VictoryPoseSound = 0x18;
constexpr int VictoryPoseFrames = 0x29;
constexpr double VictoryPoseSeconds = VictoryPoseFrames * battle_steps::IntroFrameSeconds;
// battle_main.c: BTL_handleVictorySequence: with that sound the player and the partner strike their
// poses (startAnimation), and the end box opens once both clips have played through.
constexpr std::uint32_t PlayerPoseClip = 0xb;
constexpr std::uint32_t PartnerPoseClip = 0x2a;
// std_main.c: STD_deinitializeCombat: a tournament match has no end box. The winner strikes its
// pose (startAnimation 0x2a, again each time it plays through) for 100 frames when the partner won,
// 120 when the rival did, then 20 frames pass and the match is over.
constexpr int MatchWonFrames = 0x64;
constexpr int MatchLostFrames = 0x78;
constexpr int MatchAfterFrames = 0x14;
// Before the fanfare the partner takes its stance, the healthy one whatever its HP.
constexpr std::uint32_t VictoryStanceClip = 0x21;
// The port's safeguard, not the original's: a pose that never plays through holds the box no longer
// than this many battle frames.
constexpr int PoseGuardFrames = 200;
constexpr double PoseGuardSeconds = PoseGuardFrames * battle_steps::IntroFrameSeconds;

} // namespace

namespace battle_steps {

void tickVictory(BattleScreenState& s, double seconds) {
  if (!s.victory.victoryPoseSeconds) {
    tickPoses(s, seconds);
    return;
  }
  *s.victory.victoryPoseSeconds -= seconds;
  if (*s.victory.victoryPoseSeconds > 0.0) {
    return;
  }
  s.victory.victoryPoseSeconds.reset();
  core::logDebug("[port:audio] BTL_handleVictorySequence (battle_main.c:904): the victory poses; "
                 "playSound(0, 0x18)");
  playSound(s, VictoryPoseSound);
  startPoses(s);
}

void tickMatchEnd(BattleScreenState& s, double seconds) {
  if (!s.victory.matchEndSeconds || s.victory.matchEndHeld) {
    return;
  }
  if (const std::optional<session::MusicSong> song =
          std::exchange(s.victory.matchEndSong, std::nullopt)) {
    if (session::SessionMusic* music = s.desc.session->music(); music != nullptr) {
      core::logDebug("[port:audio] STD_deinitializeCombat (std_main.c:4561): playMusic(STD_MUSIC "
                     "{}, {})",
                     song->font, song->track);
      music->playSong(*song);
    }
  }
  if (s.victory.partnerPosing && s.desc.scene != nullptr &&
      s.desc.scene->parts().actors.partnerSceneClip.partnerClipFinished()) {
    s.desc.scene->parts().actors.partnerSceneClip.playPartnerClip(PartnerPoseClip);
  }
  *s.victory.matchEndSeconds -= seconds;
  if (*s.victory.matchEndSeconds > 0.0) {
    return;
  }
  s.victory.matchEndSeconds.reset();
  core::logDebug("[port:tournament] STD_deinitializeCombat (std_main.c:4572): the match is over, "
                 "with no end box");
  close(s);
}

void startPoses(BattleScreenState& s) {
  if (s.desc.scene == nullptr) {
    openEndBox(s);
    return;
  }
  s.desc.scene->parts().actors.playerSceneClip.playPlayerSceneClip(PlayerPoseClip);
  s.desc.scene->parts().actors.partnerSceneClip.playPartnerClip(PartnerPoseClip);
  s.victory.playerPosing = true;
  s.victory.partnerPosing = true;
  s.victory.posesSeconds = 0.0;
}

// battle_main.c: BTL_handleVictorySequence: each fighter whose pose has played through goes back to
// its stance, and the end box waits for both.
void tickPoses(BattleScreenState& s, double seconds) {
  if (!s.victory.posesSeconds) {
    return;
  }
  FieldFeature& scene = *s.desc.scene;
  *s.victory.posesSeconds += seconds;
  const bool timedOut = *s.victory.posesSeconds >= PoseGuardSeconds;
  if (s.victory.playerPosing &&
      (scene.parts().actors.playerSceneClip.playerClipPlayedThrough() || timedOut)) {
    standPlayer(s);
    s.victory.playerPosing = false;
  }
  if (s.victory.partnerPosing &&
      (scene.parts().actors.partnerSceneClip.partnerClipFinished() || timedOut)) {
    scene.parts().actors.partnerSceneClip.playPartnerClip(std::nullopt);
    s.victory.partnerPosing = false;
    standPartner(s, s.fight.partnerStance, "BTL_handleVictorySequence (battle_main.c:910)");
  }
  if (s.victory.playerPosing || s.victory.partnerPosing) {
    return;
  }
  s.victory.posesSeconds.reset();
  core::logDebug("[port:battle] BTL_handleVictorySequence (battle_main.c:919): the poses are over; "
                 "handleBattleEndBox");
  openEndBox(s);
}

void releasePoses(BattleScreenState& s) {
  if (s.victory.playerPosing) {
    standPlayer(s);
  }
  if (s.victory.partnerPosing) {
    s.desc.scene->parts().actors.partnerSceneClip.playPartnerClip(std::nullopt);
  }
  s.victory.playerPosing = false;
  s.victory.partnerPosing = false;
  s.victory.posesSeconds.reset();
}

// The end box opens only after the poses (handleBattleEndBox follows them), so nothing pressed
// before reaches the box.
void openEndBox(const BattleScreenState& s) {
  if (s.fight.ending) {
    s.desc.ui->setSetting(BattlePhaseSetting, std::string{EndPhase});
  }
}

namespace {

std::optional<game::battle::BattleResult> endFight(BattleScreenState& s) {
  const std::optional<game::battle::BattleResult> finished =
      s.fight.battle ? s.fight.battle->result() : std::nullopt;
  s.coop.allyResults =
      s.fight.battle ? s.fight.battle->allyResults() : std::vector<game::battle::AllyResult>{};
  s.fight.battle.reset();
  s.coop.localFighter.reset();
  endThrow(s);
  publishHpBars(s);
  showStatusVisuals(s);
  if (s.fight.effects) {
    s.fight.effects->end();
    s.fight.effects.reset();
    showEffects(s);
  }
  s.fight.flights.reset();
  s.fight.bodies.reset();
  return finished;
}

void restoreField(BattleScreenState& s, const std::optional<game::battle::BattleResult>& finished) {
  const bool fled = finished && finished->outcome == game::battle::Outcome::Fled;
  endEscape(s);
  if (!fled && s.desc.scene != nullptr) {
    // A partner down under the flee's fade ends the battle another way: the screen comes back.
    s.desc.scene->field().releaseShade();
  }
  // BTL_deinitializeCombat reloads the map's bank only after a victory; a tournament's match ends
  // with the arena's bank again (std_setup.c: loadMapSounds(0x10)). A battle that never gave a
  // result ends as a won one.
  if (s.coop.visiting) {
    s.desc.session->keepPartnerSounds(std::nullopt);
  }
  s.desc.session->endBattleSounds(!finished ||
                                  finished->outcome == game::battle::Outcome::Victory ||
                                  finished->kind == game::battle::BattleKind::Tournament);
}

void showResult(BattleScreenState& s, const game::battle::BattleResult& result) {
  s.fight.outcome = result.outcome;
  s.coop.outcome = result.outcome;
  s.fight.won = result.outcome == game::battle::Outcome::Victory;
  const bool match = result.kind == game::battle::BattleKind::Tournament;
  // battle_main.c: BTL_deinitializeCombat: without a victory the numbers go at once
  // (removeEntityText); std_main.c: STD_deinitializeCombat removes them after any match.
  if (!s.fight.won || match) {
    s.hud.numbers.clear();
    publishNumbers(s);
  }
  if (match) {
    if (s.fight.won && s.desc.scene != nullptr) {
      s.desc.scene->parts().actors.partnerSceneClip.playPartnerClip(PartnerPoseClip);
      s.victory.partnerPosing = true;
    }
    s.victory.matchEndSeconds =
        (s.fight.won ? MatchWonFrames : MatchLostFrames) * IntroFrameSeconds +
        (MatchAfterFrames * IntroFrameSeconds);
    // STD_deinitializeCombat: a side won (no draw): playMusic(STD_MUSIC, 3) when the partner
    // did, 4 when the rival did, once the time-up box (STD_tickBattleResultScreen) is gone.
    const std::optional<std::int64_t> track =
        s.victory.matchMusic ? s.victory.matchMusic->endTrack(result.outcome, result.draw)
                             : std::nullopt;
    if (track) {
      s.victory.matchEndSong =
          session::MusicSong{.font = s.victory.matchMusic->font, .track = *track};
    }
  } else if (s.fight.won) {
    standPartner(s, VictoryStanceClip, "BTL_handleVictorySequence (battle_main.c:886)");
    core::logDebug("[port:audio] BTL_handleVictorySequence (battle_main.c:889): the fanfare; "
                   "playSound(0, 0x15)");
    playSound(s, VictorySound);
    s.victory.victoryPoseSeconds = VictoryPoseSeconds;
  }
  core::logInfo("{}", core::formatMessage(messages::BattleFinished,
                                          game::battle::outcomeTextKey(result.outcome)));
}

session::BattleAftermath settle(BattleScreenState& s, const game::battle::BattleResult& result,
                                game::battle::BattleResult& shown) {
  // A visitor's battle gives this world its bits and drops; the rest is the visitor's game's.
  auto aftermath = s.coop.visiting ? s.desc.battle->finishVisitor(*s.desc.session, result)
                                   : s.desc.battle->finish(*s.desc.session, result);
  if (s.coop.visiting) {
    s.coop.visitorResult = result;
  }
  if (!aftermath) {
    core::logError("{}",
                   core::formatMessage(messages::BattleStartFailed, aftermath.error().message));
    aftermath = session::BattleAftermath{};
  }
  // Co-op: this game's own partner fought beside a visitor's. Its share is this game's, and the
  // end box shows it with the bits and the drops the battle left here.
  if (const auto own = std::ranges::find(s.coop.allyResults, game::coop::HostPlayerId,
                                         &game::battle::AllyResult::owner);
      s.coop.visiting && own != s.coop.allyResults.end()) {
    shown = own->result;
    shown.bits = result.bits;
    shown.drops = result.drops;
    if (auto ownAftermath = s.desc.battle->finish(*s.desc.session, own->result)) {
      ownAftermath->drops = aftermath->drops;
      aftermath = std::move(*ownAftermath);
    }
    s.coop.allyResults.erase(own);
  }
  return std::move(*aftermath);
}

void publishEndBox(const BattleScreenState& s, const game::battle::BattleResult& shown,
                   const session::BattleAftermath& aftermath) {
  screens::BattleEndView view = screens::battleEndViewOf(shown, aftermath, names(s));
  const game::partner::CareLimits& limits = s.desc.session->partnerRules().care.limits;
  for (const game::partner::Stat stat : game::partner::AllStats) {
    view.statMaxima.at(static_cast<std::size_t>(stat)) =
        stat == game::partner::Stat::Hp || stat == game::partner::Stat::Mp ? limits.hpMpMax
                                                                           : limits.statMax;
  }
  if (s.desc.inventory != nullptr) {
    view.money = s.desc.inventory->inventory().money();
  }
  const game::battle::HudRules& hud = s.desc.battle->rules().hud;
  view.countDelayFrames = hud.endCountDelayFrames;
  view.waitFrames = hud.endWaitFrames;
  screens::publish(*s.desc.ui, screens::settingsOf(view), screens::BattleRevisionSetting);
  s.desc.ui->setSetting(BattlePhaseSetting,
                        std::string{s.victory.victoryPoseSeconds || s.victory.matchEndSeconds
                                        ? VictoryPhase
                                        : EndPhase});
}

} // namespace

void finish(BattleScreenState& s) {
  const std::optional<game::battle::BattleResult> finished = endFight(s);
  restoreField(s, finished);
  session::SessionMusic* music = s.desc.session->music();
  if (music != nullptr) {
    music->endBattle();
  }
  if (!finished) {
    if (music != nullptr) {
      music->leaveBattle(false);
    }
    // No end box and no exit follow: the field takes the player back now.
    if (s.desc.scene != nullptr) {
      s.desc.scene->parts().actors.playerSceneClip.playPlayerSceneClip(std::nullopt);
    }
    return;
  }
  const game::battle::BattleResult& result = *finished;
  if (s.coop.duelRival) {
    finishDuel(s, result);
    return;
  }
  showResult(s, result);
  game::battle::BattleResult shown = result;
  const session::BattleAftermath aftermath = settle(s, result, shown);
  s.fight.drops = aftermath.drops;
  if (result.outcome == game::battle::Outcome::Fled) {
    // BTL_deinitializeCombat runs BTL_handleVictorySequence (the end box with its stats and bits)
    // only for a battle not fled: the strip goes up under the black screen and the battle ends.
    core::logDebug("[port:battle] BTL_deinitializeCombat (battle_main.c:767): fled, no end box");
    s.fight.ending = true;
    close(s);
    return;
  }
  publishEndBox(s, shown, aftermath);
  s.fight.ending = true;
}

bool defeatEnemies(BattleScreenState& s) {
  if (!s.fight.battle || s.opening.intro || s.fight.ending) {
    return false;
  }
  s.fight.battle->defeatEnemies();
  return true;
}

bool runOutClock(BattleScreenState& s, std::string_view side) {
  if (!s.fight.battle || s.opening.intro || s.fight.ending) {
    return false;
  }
  s.fight.battle->runOutClock(side == "win"    ? std::optional{true}
                              : side == "lose" ? std::optional{false}
                                               : std::nullopt);
  return true;
}

bool defeatPartner(BattleScreenState& s) {
  if (!s.fight.battle || s.opening.intro || s.fight.ending) {
    return false;
  }
  s.fight.battle->defeatPartner();
  return true;
}

bool defeatAlly(BattleScreenState& s, game::coop::PlayerId owner) {
  const std::optional<game::battle::FighterId> fighter = fighterOf(s, owner);
  if (!s.fight.battle || s.opening.intro || s.fight.ending || !fighter) {
    return false;
  }
  s.fight.battle->defeatPartner(*fighter);
  return true;
}

void publishEnd(BattleScreenState& s) {
  if (active(s)) {
    return;
  }
  if (const auto outcome = std::exchange(s.fight.outcome, std::nullopt)) {
    publishOn(s.desc.events, BattleEnded{.outcome = *outcome});
  }
}

void close(BattleScreenState& s) {
  if (!s.fight.ending) {
    return;
  }
  s.fight.ending = false;
  s.victory.victoryPoseSeconds.reset();
  s.victory.matchEndSeconds.reset();
  s.hud.numbers.clear();
  publishNumbers(s);
  publishHpBars(s);
  releasePoses(s);
  s.desc.ui->setSetting(BattlePhaseSetting, std::string{ClosingPhase});
  // The drops land on the battle's map, on a free cell of its collision.
  const assets::MapCollision openGround;
  const assets::MapCollision& collision =
      s.desc.scene != nullptr ? s.desc.scene->field().collision() : openGround;
  const std::optional<assets::CollisionCell> player =
      s.desc.scene != nullptr
          ? std::optional{assets::collisionCellAt(s.desc.scene->field().player().position)}
          : std::nullopt;
  for (const game::battle::Drop& drop : std::exchange(s.fight.drops, {})) {
    if (s.desc.fieldItems != nullptr &&
        !s.desc.fieldItems->dropItem(
            s.fight.map, drop.item,
            {static_cast<float>(drop.position.x), 0.0F, static_cast<float>(drop.position.z)},
            collision, player)) {
      core::logInfo("{}", core::formatMessage(messages::BattleDropLost, drop.item));
    }
  }
  startExit(s);
  if (!s.leave.exit) {
    closeMenu(s);
  }
}

} // namespace battle_steps

} // namespace dwe::app
