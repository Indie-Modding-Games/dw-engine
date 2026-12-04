#include "versus/match/VersusArena.hpp"

#include <FieldClock.hpp>
#include <dwe/assets/asset_id.hpp>
#include <dwe/core/error.hpp>
#include <dwe/core/log.hpp>
#include <dwe/localization/catalog.hpp>
#include <dwe/screens/name_keys.hpp>

#include <glm/mat4x4.hpp>

#include <algorithm>
#include <expected>
#include <utility>
#include <vector>

#include "battle_motion.hpp"
#include "field/SpeciesBox.hpp"
#include "field/scene/FieldParts.hpp"

namespace dwe::app::versus_arena {

namespace {

// The system bank's sounds (playSound(0, n)).
constexpr std::int64_t SystemSoundSlot = 0;
constexpr double ShowFrameSeconds = 1.0 / 20.0;

// No technique effects and no status marks over the stage.
void hideBattleOverlays(VersusArenaState& s) {
  showBattleEffects(*s.world.scene, nullptr, false, s.fight.effectFrames);
  showBattleStatus(*s.world.scene, nullptr, s.world.desc.species, s.world.enemyNpcs,
                   &s.world.shotColumns);
}

// The arena's model, drawn or put away; refused when its id is no asset.
core::Result<void> showArena(VersusArenaState& s, bool shown) {
  auto model = assets::AssetId::parse(arena(s).model);
  if (!model) {
    return std::unexpected{model.error()};
  }
  s.world.scene->parts().maps.props.setProps(*model, shown ? std::vector<glm::mat4>{glm::mat4{1.0F}}
                                                           : std::vector<glm::mat4>{});
  return {};
}

} // namespace

void setUp(VersusArenaState& s) {
  const assets::DigimonTable* species = s.world.desc.species;
  s.world.scene->parts().actors.speciesModels.attachSpeciesRadius([species](std::string_view id) {
    const auto* row = species != nullptr ? species->find(id) : nullptr;
    return row != nullptr ? static_cast<float>(row->radius) : 0.0F;
  });
  if (s.world.desc.audio != nullptr) {
    s.world.sound.emplace(*s.world.desc.audio, *s.world.desc.files);
    s.world.sound->attachPartner([&s] { return s.world.drawn[0]; });
    s.world.scene->parts().actors.clipSounds.attachSound(
        &*s.world.sound, [species](std::string_view id) { return speciesBoxOf(species, id); });
  }
  if (s.world.desc.audio != nullptr) {
    s.world.music.emplace(*s.world.desc.audio, *s.world.desc.files, session::MusicFacts{});
  }
  if (s.world.desc.ui != nullptr) {
    s.world.matchScreen.emplace(s.world.desc.ui);
  }
  if (const auto shown = showArena(s, true); !shown) {
    core::logWarning("versus: the arena {} is not drawn: {}", arena(s).model,
                     shown.error().message);
  }
  showStage(s, game::tournament::MatchCamera{arena(s).camera}.view(
                   arena(s).start.partner, arena(s).start.rival, std::nullopt));
}

bool showFighters(VersusArenaState& s, const game::battle::BattleState& state) {
  if (state.fighters.size() < 2) {
    return false;
  }
  const std::string& partner = state.fighters[0].combatant.species;
  const std::string& rival = state.fighters[1].combatant.species;
  bool shown = true;
  if (s.world.drawn[0] != partner) {
    if (auto loaded = s.world.scene->parts().actors.speciesModels.showPartnerSpecies(partner);
        loaded) {
      s.world.drawn[0] = partner;
    } else {
      core::logWarning("versus: the host's fighter {} is not drawn: {}", partner,
                       loaded.error().message);
      shown = false;
    }
  }
  if (s.world.drawn[1] != rival) {
    s.world.scene->parts().battle.stageFighters.clearStageFighters();
    hideBattleOverlays(s);
    s.world.drawn[1].clear();
    const game::battle::Point at = state.fighters[1].position;
    if (s.world.scene->parts().battle.stageFighters.addStageFighter(
            VersusRivalFighter, rival, {static_cast<float>(at.x), static_cast<float>(at.z)},
            assets::yawFromOriginal(arena(s).rivalYaw))) {
      s.world.drawn[1] = rival;
    } else {
      shown = false;
    }
  }
  return shown;
}

VersusArenaRig* rigOf(VersusArenaState& s, const game::battle::Battle& battle) {
  for (VersusArenaRig& rig : s.fight.rigs) {
    if (rig.battle == &battle) {
      return &rig;
    }
  }
  return nullptr;
}

void prepare(VersusArenaState& s, game::battle::Battle& battle) {
  if (!showFighters(s, battle.state())) {
    core::logWarning("versus: a fighter's model is missing: its battle times its moves without "
                     "it, and the other machine may not");
  }
  VersusArenaRig* rig = rigOf(s, battle);
  if (rig == nullptr) {
    rig = &s.fight.rigs.emplace_back(
        VersusArenaRig{.battle = &battle, .bodies = nullptr, .flights = nullptr});
  }
  // The battle at this address is a new one: it holds none of the last one's flights.
  rig->flights.reset();
  rig->bodies = std::make_unique<BattleEffectBodies>(battle, s.world.scene.get(),
                                                     s.world.desc.species, s.world.enemyNpcs);
  // The fighters move and time their animations by their models' clips, and the techniques fly as
  // their effect scripts do (battle_screen.cpp: BattleScreen::start).
  for (game::battle::FighterId id = 0; id < battle.state().fighters.size(); ++id) {
    if (std::optional<game::battle::FighterClips> clips = rig->bodies->clips(id)) {
      battle.setClips(id, std::move(*clips));
    }
  }
  rig->flights = std::make_unique<game::battle::ScriptedFlights>(
      [files = s.world.desc.files](std::string_view move) {
        return session::readMoveEffect(*files, move);
      },
      *rig->bodies, rig->bodies.get());
  battle.setFlights(rig->flights.get());
}

void battlesOver(VersusArenaState& s) {
  if (s.fight.shown == nullptr) {
    return;
  }
  s.fight.shown = nullptr;
  if (s.fight.effects) {
    s.fight.effects->end();
  }
  s.fight.effects.reset();
  s.fight.camera.reset();
  s.fight.figures.clear();
  s.show.phase = VersusArenaPhase::Done;
  s.show.intro.reset();
  s.show.banner.reset();
  s.show.timeUp.reset();
  s.show.letters.reset();
  s.show.drawLetters.reset();
  s.show.endCamera.reset();
  s.show.finalLetters.reset();
  s.show.finalDraw.reset();
  s.show.scoring = false;
  if (s.world.matchScreen) {
    s.world.matchScreen->hide();
  }
  if (s.world.music) {
    s.world.music->stopSong();
  }
  hideBattleOverlays(s);
  s.world.scene->parts().battle.fighters.releaseFighters();
  s.world.drawn = {};
  showStage(s, s.show.view);
}

void useArena(VersusArenaState& s, std::int32_t index) {
  const auto wanted = static_cast<std::size_t>(
      std::clamp(index, 0, static_cast<std::int32_t>(s.world.desc.arenas.size()) - 1));
  if (wanted == s.world.arenaIndex) {
    return;
  }
  static_cast<void>(showArena(s, false));
  s.world.arenaIndex = wanted;
  static_cast<void>(showArena(s, true));
  s.show.view = game::tournament::MatchCamera{arena(s).camera}.view(
      arena(s).start.partner, arena(s).start.rival, std::nullopt);
  showStage(s, s.show.view);
  core::logInfo("versus: the series is on arena {} ({})", s.world.arenaIndex, arena(s).model);
}

bool preloadArena(VersusArenaState& s) {
  while (s.world.preloaded < s.world.desc.arenas.size()) {
    const std::string& model = s.world.desc.arenas[s.world.preloaded++].model;
    if (model == arena(s).model) {
      continue;
    }
    if (auto id = assets::AssetId::parse(model)) {
      // Drawn once and hidden again: the scene keeps the loaded model for when it is used.
      s.world.scene->parts().maps.props.setProps(*id, {glm::mat4{1.0F}});
      s.world.scene->parts().maps.props.setProps(*id, {});
      return true;
    }
  }
  return false;
}

const session::TournamentAdapter::ArenaStage& arena(const VersusArenaState& s) {
  return s.world.desc.arenas.at(s.world.arenaIndex);
}

std::string speciesName(const VersusArenaState& s, const std::string& id) {
  const screens::NameKeys names{s.world.desc.species, nullptr, nullptr};
  return localization::tr(names.species(id));
}

void menuSound(VersusArenaState& s, std::int32_t sound) {
  playSound(s, sound);
}

void playSong(VersusArenaState& s, std::int32_t track) {
  if (s.world.music && arena(s).musicFont) {
    s.world.music->playSong({.font = *arena(s).musicFont, .track = track});
  }
}

void playSound(VersusArenaState& s, std::int32_t sound) {
  if (s.world.sound) {
    s.world.sound->playSound(SystemSoundSlot, sound);
  }
}

void tick(VersusArenaState& s, double seconds) {
  // The fighters start each tick where they stand (PlaySession::tickSystems does the same).
  s.world.scene->parts().battle.fighters.settleActors(seconds);
  if (s.fight.shown == nullptr) {
    return;
  }
  // The series' winner's letters over the last score screen run at the original's 20 frames a
  // second on their own.
  if (s.show.scoring && (s.show.finalLetters || s.show.finalDraw)) {
    s.show.letterSeconds += seconds;
    while (s.show.letterSeconds >= ShowFrameSeconds) {
      s.show.letterSeconds -= ShowFrameSeconds;
      if (s.show.finalLetters) {
        s.show.finalLetters->tick();
      }
      if (s.show.finalDraw) {
        s.show.finalDraw->tick();
      }
    }
    showStage(s, s.show.view);
  }
  for (std::size_t index = 0; index < s.fight.figures.size() && index < 2; ++index) {
    const std::optional<std::int32_t> npc =
        index == 0 ? std::nullopt : std::optional<std::int32_t>{VersusRivalFighter};
    s.world.scene->parts().battle.fighters.holdFighter(npc, s.fight.figures[index]);
  }
  s.world.scene->parts().battle.fighters.runFighters(seconds);
}

void update(VersusArenaState& s, double frameSeconds, float alpha,
            const GraphicsOptions& graphics) {
  s.world.scene->parts().look.graphics.setGraphics(graphics);
  s.world.scene->update(frameSeconds, alpha, features::field::FieldClock::Frozen);
}

} // namespace dwe::app::versus_arena

namespace dwe::app {

core::Result<std::unique_ptr<VersusArena>> VersusArena::create(VersusArenaDesc desc) {
  if (desc.renderer == nullptr || desc.files == nullptr || desc.arenas.empty()) {
    return core::fail("versus arena: no renderer, no packs or no arena");
  }
  auto clock = std::make_unique<ruleset::GameClock>(desc.clock);
  // The field's start map stands under the arena's stage, hidden with its characters (the
  // tournament's arena is drawn the same way over its cup's map).
  FieldSceneDesc field;
  field.clock = clock.get();
  auto scene = FieldFeature::create(*desc.renderer, *desc.files, field);
  if (!scene) {
    return std::unexpected{scene.error()};
  }
  return std::unique_ptr<VersusArena>{
      new VersusArena{std::move(desc), std::move(clock), std::move(*scene)}};
}

VersusArena::VersusArena(VersusArenaDesc desc, std::unique_ptr<ruleset::GameClock> clock,
                         std::unique_ptr<FieldFeature> scene) {
  state_.world.desc = std::move(desc);
  state_.world.clock = std::move(clock);
  state_.world.scene = std::move(scene);
  state_.world.shotColumns = readShotColumns(state_.world.desc.files);
  versus_arena::setUp(state_);
}

VersusArena::~VersusArena() = default;

void VersusArena::prepare(game::battle::Battle& battle) {
  versus_arena::prepare(state_, battle);
}

bool VersusArena::preloadArena() {
  return versus_arena::preloadArena(state_);
}

void VersusArena::battleStarted(game::battle::Battle& battle) {
  versus_arena::battleStarted(state_, battle);
}

void VersusArena::battleFrame(const game::battle::Battle& battle,
                              std::span<const game::battle::BattleEvents> ticks) {
  versus_arena::battleFrame(state_, battle, ticks);
}

void VersusArena::battlesOver() {
  versus_arena::battlesOver(state_);
}

void VersusArena::useArena(std::int32_t arena) {
  versus_arena::useArena(state_, arena);
}

bool VersusArena::presenting() const {
  return versus_arena::presenting(state_);
}

void VersusArena::presentFrame(bool confirm) {
  versus_arena::presentFrame(state_, confirm);
}

void VersusArena::showScore(bool shown, bool last, std::optional<std::size_t> winner) {
  versus_arena::showScore(state_, shown, last, winner);
}

void VersusArena::menuSound(std::int32_t sound) {
  versus_arena::menuSound(state_, sound);
}

void VersusArena::addSettings(screens::ScreenSettings& out) const {
  versus_arena::addSettings(state_, out);
}

void VersusArena::tick(double seconds) {
  versus_arena::tick(state_, seconds);
}

void VersusArena::update(double frameSeconds, float alpha, const GraphicsOptions& graphics) {
  versus_arena::update(state_, frameSeconds, alpha, graphics);
}

} // namespace dwe::app
