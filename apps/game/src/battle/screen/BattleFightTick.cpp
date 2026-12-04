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

// btl.c: loadBattleData: the partner's species bank is in slot 4 and enemy i's in slot 4 + i.
constexpr std::int64_t PartnerSoundSlot = 4;

} // namespace

namespace battle_steps {

void tick(BattleScreenState& s, double seconds) {
  syncBag(s);
  tickVictory(s, seconds);
  tickMatchEnd(s, seconds);
  s.hud.numbersShownFor += seconds;
  if (s.fight.battle) {
    tickBattle(s, seconds);
  } else {
    tickNumbers(s, seconds);
  }
  publishNumbersBetween(s);
  if (s.leave.exit) {
    tickExit(s, seconds);
  }
  if (!s.fight.battle) {
    tickMenu(s, seconds);
  }
  showFighters(s, seconds);
}

glm::vec3 partnerWorld(const BattleScreenState& s) {
  const game::battle::Point at = s.fight.battle->state().partner().position;
  return {static_cast<float>(at.x), 0.0F, static_cast<float>(at.z)};
}

bool openingStance(const BattleScreenState& s, const ui::UiCommand& command) {
  using game::battle::Command;
  const auto* number = std::get_if<double>(&command.value);
  if (command.name != BattleCommandName || number == nullptr || !s.fight.battle ||
      s.fight.battle->system() != game::battle::BattleSystemId::Folder) {
    return false;
  }
  const auto chosen = static_cast<Command>(static_cast<int>(*number));
  return chosen == Command::Attack || chosen == Command::Moderate || chosen == Command::Distance ||
         chosen == Command::Defend;
}

void tickBattle(BattleScreenState& s, double seconds) {
  if (s.opening.intro) {
    tickIntro(s, seconds);
    return;
  }
  if (!s.fight.partnerBeforeFrame) {
    s.fight.partnerBeforeFrame = s.fight.battle->state().partner().position;
  }
  s.fight.battle->advance(seconds, [&s](const game::battle::BattleEvents& frame) {
    // tamerTickBattle runs before the fighters move: the player looks where the partner stood as
    // the frame began.
    facePlayerToPartner(s, *s.fight.partnerBeforeFrame);
    s.fight.partnerBeforeFrame = s.fight.battle->state().partner().position;
    // battle_main.c: BTL_battleMain: BTL_tickPartnerWaypointTrail after the fighters moved.
    if (s.desc.scene != nullptr) {
      s.desc.scene->field().tickBattleTrail(partnerWorld(s));
    }
    if (s.fight.effects) {
      if (const render::MapCamera* camera =
              s.desc.scene != nullptr ? s.desc.scene->parts().view.camera.camera() : nullptr) {
        s.fight.effects->setView(effectViewOf(*camera));
      }
      s.fight.effects->frame(frame, s.fight.battle->moves());
      ++s.fight.effectFrames;
    }
    stepNumbers(s, frame);
    stepFieldEffects(s, frame);
    stepMenu(s, true);
    stepShout(s);
    stepThrow(s);
    stepEscape(s);
  });
  publish(s);
  takeFigures(s);
  publishHpBars(s);
  showEffects(s);
  showStatusVisuals(s);
  if (s.fight.battle->finished()) {
    finish(s);
  }
}

// battle_effect.c: BTL_renderEFEEngine: what the effects drew on the battle's last frame.
void showEffects(const BattleScreenState& s) {
  if (s.desc.scene != nullptr) {
    showBattleEffects(*s.desc.scene, s.fight.effects ? &*s.fight.effects : nullptr,
                      s.fight.battle.has_value(), s.fight.effectFrames);
  }
}

// battle_effect.c: the status visuals over the fighters (game::battle::StatusVisuals), with each
// fighter's actor and its species' height and radius; none once the battle is over.
void showStatusVisuals(const BattleScreenState& s) {
  if (s.desc.scene != nullptr) {
    showBattleStatus(*s.desc.scene, s.fight.battle ? &*s.fight.battle : nullptr, s.desc.species,
                     s.fight.fighterNpcs, s.fight.shotColumns ? &*s.fight.shotColumns : nullptr);
  }
}

// The world's objects tick once a battle frame (BTL_battleTickFrame: tickObjects), the field's
// effects among them; a thrown item's healing particles (item.c: addHealingParticleEffect) rise
// over the partner from where it stands. They roll their own: with the original's rolls the battle
// does not spend theirs (a guess, as the item particles' velocities).
void stepFieldEffects(const BattleScreenState& s, const game::battle::BattleEvents& frame) {
  if (s.desc.scene == nullptr) {
    return;
  }
  FieldEffects& effects = s.desc.scene->parts().overlays.fx.fieldEffects();
  effects.tickFrame();
  for (const game::battle::BattleEvent& event : frame) {
    if (event.kind != game::battle::EventKind::HealingShown) {
      continue;
    }
    const game::battle::Fighter& partner = s.fight.battle->state().fighters.at(event.fighter);
    // The original's axes: z the other way.
    effects.addHealing({partner.position.x, 0, -partner.position.z}, partner.combatant.height,
                       partner.combatant.radius, event.amount != 0);
    core::logDebug("[port:battle] addHealingParticleEffect (particle.c): over the partner{}",
                   event.amount != 0 ? ", with the ring" : "");
  }
}

bool reacting(const BattleScreenState& s) {
  if (!s.fight.battle) {
    return false;
  }
  const game::battle::FighterId own = s.coop.localFighter.value_or(game::battle::PartnerId);
  return s.coop.shared || s.fight.battle->state().finisher.charging ||
         screens::deathCountdownTimerOf(*s.fight.battle, own) || s.hud.bagShown ||
         s.throws.thrown.has_value() || s.fight.battle->state().thrownItem.has_value() ||
         s.fight.battle->thrownItemOf(own).has_value();
}

// Each fighter's place, facing and clip are the battle's (battle_main.c: the fighters are the
// partner's and the NPCs' entities, which the battle moves, turns and animates itself).
void takeFigures(BattleScreenState& s) {
  const game::battle::BattleState& state = s.fight.battle->state();
  s.fight.figures = fighterFiguresOf(state, PartnerSoundSlot);
  s.fight.partnerStance = static_cast<std::uint32_t>(game::battle::stanceClipOf(state.partner()));
}

void showFighters(BattleScreenState& s, double seconds) {
  if (s.desc.scene == nullptr || s.fight.figures.empty()) {
    return;
  }
  for (std::size_t index = 0; index < s.fight.figures.size(); ++index) {
    std::optional<std::int32_t> npc;
    if (index > 0) {
      // The beaten enemies walk off on their own (startExit).
      if (index > s.fight.fighterNpcs.size() ||
          (s.leave.enemiesLeft && index <= s.fight.enemyNpcs.size())) {
        continue;
      }
      npc = s.fight.fighterNpcs[index - 1];
    }
    if (!s.desc.scene->parts().battle.fighters.holdFighter(npc, s.fight.figures[index]) &&
        seconds == 0.0) {
      core::logWarning("{}",
                       core::formatMessage(messages::FighterNotShown, index, npc.value_or(-1)));
    }
  }
  s.desc.scene->parts().battle.fighters.runFighters(seconds);
}

// The partner stands again (BTL_handleVictorySequence restarts its stance around the poses).
void standPartner(BattleScreenState& s, std::uint32_t clip, std::string_view origin) {
  if (s.fight.figures.empty()) {
    return;
  }
  FighterFigure& partner = s.fight.figures.front();
  partner.clip = clip;
  ++partner.starts;
  partner.frozen = false;
  core::logDebug("[port:battle] {}: the partner startAnimation({:#x})", origin, clip);
}

void playSound(const BattleScreenState& s, std::int64_t sound) {
  if (game::story::SoundPort* port = s.desc.session->sound(); port != nullptr) {
    port->playSound(0, sound);
  }
}

} // namespace battle_steps

} // namespace dwe::app
