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

namespace dwe::app {

namespace {

// battle_setup.c: BTL_handleBattleIntro: the banner's sounds, in slot 0.
constexpr std::int64_t BannerSound = 0x10;
constexpr std::int64_t BurstSound = 0x11;

} // namespace

namespace battle_steps {

// The opening runs at the original's battle rate, a frame each 3 of the screen's
// (BTL_battleTickFrame waits for VSync(3)), and the battle does not run meanwhile.
void tickIntro(BattleScreenState& s, double seconds) {
  if (s.hud.quickStart && s.opening.intro->current() == screens::IntroStep::Anger &&
      !s.fight.battle->state().matchClock) {
    skipIntro(s);
    return;
  }
  s.opening.seconds += seconds;
  while (s.opening.intro && s.opening.seconds >= IntroFrameSeconds) {
    s.opening.seconds -= IntroFrameSeconds;
    stepMenu(s, false);
    const screens::IntroStep before = s.opening.intro->current();
    if (before == screens::IntroStep::Banner) {
      stepRetreat(s);
      s.opening.intro->holdBurst(!stepFlight(s, IntroFrameSeconds));
    }
    s.opening.intro->step();
    const screens::IntroStep after = s.opening.intro->current();
    if (after == before) {
      continue;
    }
    game::story::SoundPort* sound = s.desc.session->sound();
    if (after == screens::IntroStep::Banner) {
      if (s.fight.battle && s.fight.battle->state().matchClock) {
        s.hud.menu.openForMatch();
        core::logDebug("[port:tournament] STD_addCommandMenu (std_main.c:7504): the command strip "
                       "stands at the foot of the screen");
      } else {
        s.hud.menu.open();
      }
      publishMenu(s);
      core::logDebug("[port:battle] BTL_initializeCommandMenu (command_menu.c:153): the command "
                     "strip drops in");
      startRetreat(s);
      startFlight(s);
      core::logDebug("[port:battle] BTL_handleBattleIntro (battle_setup.c:226): the banner "
                     "gathers; playSound(0, 0x10)");
      if (sound != nullptr) {
        sound->playSound(0, BannerSound);
      }
    } else if (after == screens::IntroStep::Burst) {
      endRetreat(s);
      endFlight(s);
      core::logDebug("[port:battle] BTL_handleBattleIntro (battle_setup.c:321): the banner "
                     "bursts; playSound(0, 0x11)");
      if (sound != nullptr) {
        sound->playSound(0, BurstSound);
      }
    } else if (after == screens::IntroStep::Done) {
      if (s.desc.scene != nullptr) {
        s.desc.scene->field().startBattleTrail(partnerWorld(s));
      }
      core::logDebug("[port:battle] BTL_handleBattleIntro (battle_setup.c:328): GAME_STATE 1, "
                     "the fight starts; command strip timer {}",
                     s.hud.menu.frames());
      s.opening.intro.reset();
      s.desc.ui->setSetting(BattlePhaseSetting, std::string{FightPhase});
      publish(s);
    }
  }
}

// Quick battle start (an engine improvement): the fight starts on the frame the opening would
// have begun. The opening's end comes at once (battle_setup.c: BTL_handleBattleIntro:303-328): the
// command strip is open, the NPCs on screen that do not fight leave the map with those off it
// (btl.c: handleBattleStart:277), and the player stands in his battle stance where he was, with
// the way he kept untouched; the burst's sound marks the start. The original waits at least 20
// frames of anger marks and the banner's 200 (fewer once the player is back), at 20 a second.
void skipIntro(BattleScreenState& s) {
  s.hud.menu.open();
  publishMenu(s);
  startFlight(s);
  endFlight(s);
  if (s.desc.scene != nullptr) {
    standPlayer(s);
    s.desc.scene->field().startBattleTrail(partnerWorld(s));
  }
  if (game::story::SoundPort* sound = s.desc.session->sound(); sound != nullptr) {
    sound->playSound(0, BurstSound);
  }
  core::logDebug("[port:battle] quick battle start: BTL_handleBattleIntro (battle_setup.c:207) "
                 "skipped, GAME_STATE 1 at once");
  s.opening.intro.reset();
  s.desc.ui->setSetting(BattlePhaseSetting, std::string{FightPhase});
  publish(s);
  publishIntro(s);
}

// Once a drawn frame, not once a tick: the banner's document redraws its hundred and more pieces
// on each published frame, and a slow frame that runs several ticks would draw them again for
// each, slowing the next frame further.
// btl.c: renderFleeBubble keeps each mark within 140 pixels of the original screen's centre across
// and 100 up and down, so the mark of an NPC at the edge still shows.
screens::AngerAnchor keptOnScreen(const BattleScreenState& s, screens::AngerAnchor anchor) {
  const render::MapCamera* camera =
      s.desc.scene != nullptr ? s.desc.scene->parts().view.camera.camera() : nullptr;
  if (!anchor || camera == nullptr || camera->scale() <= 0.0F) {
    return anchor;
  }
  constexpr glm::vec2 MarkReach{140.0F, 100.0F};
  const glm::vec2 viewport = camera->viewportSize();
  const glm::vec2 pixel{anchor->x * viewport.x, anchor->y * viewport.y};
  const glm::vec2 fromCentre =
      glm::clamp((pixel - (viewport / 2.0F)) / camera->scale(), -MarkReach, MarkReach);
  const glm::vec2 kept = ((fromCentre * camera->scale()) + (viewport / 2.0F)) / viewport;
  return screens::WindowFraction{.x = kept.x, .y = kept.y};
}

void showIntro(BattleScreenState& s, const BattleEnemyAnchor& anchor) {
  if (s.opening.intro && s.opening.intro->current() == screens::IntroStep::Anger) {
    for (std::size_t index = 0; index < s.opening.enemies.size(); ++index) {
      s.opening.angerAnchors.at(index) =
          keptOnScreen(s, anchor(s.opening.enemies[index], s.opening.intro->angerLift()));
    }
    s.opening.fleeAnchors = runOffAnchors(s, s.opening.intro->angerLift());
    for (screens::AngerAnchor& flee : s.opening.fleeAnchors) {
      flee = keptOnScreen(s, flee);
    }
  }
  publishIntro(s);
}

void publishIntro(const BattleScreenState& s) {
  const screens::BattleIntroView view =
      s.opening.intro ? screens::battleIntroViewOf(*s.opening.intro, s.opening.angerAnchors,
                                                   s.opening.fleeAnchors)
                      : screens::BattleIntroView{};
  screens::publish(*s.desc.ui, screens::settingsOf(view, s.opening.enemies.size()),
                   screens::IntroRevisionSetting);
}

} // namespace battle_steps

} // namespace dwe::app
