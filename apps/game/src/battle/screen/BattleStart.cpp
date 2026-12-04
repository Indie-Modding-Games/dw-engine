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
#include "field/actors/FieldActor.hpp"
#include "partner/menu/PartnerMenu.hpp"

namespace dwe::app {

// data/battle (dwx: BTL_AURA_PROJECTILE_TYPES): each original type's flattened shot sprite.
constexpr std::string_view BattleData = "data/battle";

std::map<std::string, std::int32_t, std::less<>>
readShotColumns(const assets::VirtualFileSystem* files) {
  std::map<std::string, std::int32_t, std::less<>> columns;
  if (files == nullptr) {
    return columns;
  }
  const auto skip = [](const core::Error& error) {
    core::logWarning("[port:battle] {} is not read ({}): the flattened shots are not drawn",
                     BattleData, error.message);
  };
  const auto id = assets::AssetId::parse(BattleData);
  if (!id) {
    skip(id.error());
    return columns;
  }
  const auto bytes = files->read(*id);
  if (!bytes) {
    skip(bytes.error());
    return columns;
  }
  const auto root = core::parseYaml(
      std::string_view{reinterpret_cast<const char*>(bytes->data()), bytes->size()});
  if (!root) {
    skip(root.error());
    return columns;
  }
  const core::YamlNode* shots = root->find("flattened_shots");
  if (shots == nullptr || !shots->isSequence()) {
    return columns;
  }
  for (const core::YamlNode& shot : shots->items()) {
    const core::YamlNode* digimon = shot.find("digimon");
    const core::YamlNode* sprite = shot.find("sprite");
    std::int32_t column = 0;
    if (digimon == nullptr || sprite == nullptr || !sprite->isScalar()) {
      continue;
    }
    const std::string& text = sprite->text();
    if (std::from_chars(text.data(), text.data() + text.size(), column).ec == std::errc{}) {
      columns.emplace(digimon->text(), column);
    }
  }
  return columns;
}

namespace battle_steps {

namespace {

std::string enemyListOf(const std::vector<game::battle::Combatant>& combatants) {
  std::string enemies;
  for (const game::battle::Combatant& enemy : combatants) {
    enemies +=
        enemies.empty() ? enemy.species : std::string{messages::ListSeparator} + enemy.species;
  }
  return enemies;
}

void resetCoop(BattleScreenState& s, bool visiting, std::optional<game::coop::PlayerId> duelRival) {
  s.coop.visiting = visiting;
  s.coop.duelRival = duelRival;
  s.coop.duelResult.reset();
  s.coop.visitorResult.reset();
  s.coop.allyResults.clear();
  s.leave.enemiesLeft = false;
  s.coop.leftMap.clear();
  s.coop.outcome.reset();
}

void setUpBodies(BattleScreenState& s) {
  // The ground also knows where the field draws the fighters' models (BTL_tickEnemyAI projects an
  // enemy's node 1).
  s.fight.ground.reset();
  if (s.desc.ground != nullptr && s.desc.scene != nullptr) {
    s.fight.ground.emplace(*s.desc.ground, *s.desc.scene, s.fight.fighterNpcs);
  }
  s.fight.battle->setGround(s.fight.ground ? &*s.fight.ground : s.desc.ground);
  s.fight.bodies.emplace(*s.fight.battle, s.desc.scene, s.desc.species, s.fight.fighterNpcs);
  // The fighters move and time their animations by their models' clips, and the techniques fly as
  // their effect scripts do.
  for (game::battle::FighterId id = 0; id < s.fight.battle->state().fighters.size(); ++id) {
    if (std::optional<game::battle::FighterClips> clips = s.fight.bodies->clips(id)) {
      s.fight.battle->setClips(id, std::move(*clips));
    }
  }
  s.fight.flights.reset();
  if (s.desc.files != nullptr) {
    s.fight.flights.emplace(
        [files = s.desc.files](std::string_view move) {
          return session::readMoveEffect(*files, move);
        },
        *s.fight.bodies, &*s.fight.bodies);
    s.fight.battle->setFlights(&*s.fight.flights);
  }
}

void useSounds(BattleScreenState& s, const std::vector<game::battle::Combatant>& introEnemies) {
  s.desc.session->startBattleSounds();
  // btl.c: loadBattleData loads each enemy's species bank into slot 4 + its place.
  std::vector<std::string> enemySpecies;
  for (const game::battle::Combatant& enemy : introEnemies) {
    enemySpecies.push_back(enemy.species);
  }
  s.desc.session->useEnemySounds(enemySpecies);
  // A co-op battle: each ally sounds as its own species, and in a visitor's battle the fighting
  // partner as the visitor's (an engine addition, apps/docs/architecture/coop-combat.md §4).
  std::vector<std::string> allySpecies;
  for (const game::battle::AllyState& ally : s.fight.battle->state().allies) {
    allySpecies.push_back(s.fight.battle->state().fighters.at(ally.id).combatant.species);
  }
  s.desc.session->useAllySounds(allySpecies);
  if (s.coop.visiting) {
    s.desc.session->keepPartnerSounds(s.fight.battle->state().partner().combatant.species);
  }
}

void setUpEffects(BattleScreenState& s) {
  if (s.desc.files != nullptr) {
    if (game::story::SoundPort* sound = s.desc.session->sound(); sound != nullptr) {
      s.fight.effects.emplace(*s.desc.files, *sound);
    } else {
      s.fight.effects.emplace(*s.desc.files);
    }
    s.fight.effects->setBodies(*s.fight.bodies);
    s.fight.effects->useRolls(s.fight.battle->originalRolls(), &s.fight.battle->hitParticles());
  }
}

void openIntro(BattleScreenState& s, std::vector<game::battle::Combatant> introEnemies) {
  // btl.c: handleBattleStart marks each enemy with an anger bubble before the battle loads, and
  // battle_setup.c: BTL_handleBattleIntro shows the "BATTLE" banner before the fight starts.
  // The banner spells the word in the player's language; English draws the original's pieces.
  s.opening.intro.emplace(s.fight.battlesStarted++, screens::bannerPlacesOf(localization::tr(
                                                        game::battle::BannerShapeTextKey)));
  // The command strip opens with the banner (BTL_initializeCombat, just before it).
  s.hud.menu = {};
  // BTL_initializePartnerStatusBars: the partner's bars wait off the right edge.
  s.hud.bars.reset();
  s.hud.shout.clear();
  publishShout(s);
  s.hud.menuSeconds = 0.0;
  s.fight.closing = false;
  publishMenu(s);
  s.opening.enemies = std::move(introEnemies);
  s.opening.angerAnchors.assign(s.opening.enemies.size(), std::nullopt);
  s.opening.fleeAnchors.clear();
  s.opening.seconds = 0.0;
  s.opening.retreat.reset();
  endEscape(s);
  core::logDebug("[port:battle] handleBattleStart (btl.c:237): {} anger bubbles; "
                 "BTL_handleBattleIntro (battle_setup.c:207) follows",
                 s.opening.enemies.size());
  s.desc.ui->setSetting(BattlePhaseSetting, std::string{IntroPhase});
  publish(s);
  publishIntro(s);
  s.desc.ui->show(BattleDocument, true);
}

} // namespace

core::Result<void> start(BattleScreenState& s, session::BattleRequest request,
                         std::vector<std::int32_t> enemyNpcs, bool fixedFight) {
  if (active(s)) {
    return core::fail(std::string{messages::BattleAlreadyRunning});
  }
  const std::string enemies = enemyListOf(request.enemies);
  const std::string map = request.map;
  std::vector<game::battle::Combatant> introEnemies = request.enemies;
  const session::BattleMusicFacts music = musicFactsOf(s, request);
  s.victory.matchMusic = request.matchMusic;
  s.victory.matchEndSong.reset();
  // After the music's facts: trigger 1 changes the battle's rules, not its song.
  applyFixedFight(request, fixedFight);
  const bool visiting = request.visitor.has_value();
  const std::optional<game::coop::PlayerId> duelRival =
      request.duel ? std::optional<game::coop::PlayerId>{request.duel->owner} : std::nullopt;
  addCoopAllies(s, request);
  std::vector<std::int32_t> fighterNpcs = enemyNpcs;
  if (duelRival) {
    request.allies.clear();
    fighterNpcs.push_back(allyFighterSlot(*duelRival));
  }
  for (const session::BattleAlly& ally : request.allies) {
    fighterNpcs.push_back(allyFighterSlot(ally.owner));
  }
  auto battle = s.desc.battle->start(*s.desc.session, std::move(request));
  if (!battle) {
    return std::unexpected{battle.error()};
  }
  resetCoop(s, visiting, duelRival);
  s.fight.battle.emplace(std::move(*battle));
  if (!s.fight.shotColumns) {
    s.fight.shotColumns = readShotColumns(s.desc.files);
  }
  s.fight.partnerBeforeFrame.reset();
  s.fight.effects.reset();
  s.fight.enemyNpcs = std::move(enemyNpcs);
  s.fight.fighterNpcs = std::move(fighterNpcs);
  s.coop.localFighter = s.coop.visiting
                            ? fighterOf(s, game::coop::HostPlayerId)
                            : std::optional<game::battle::FighterId>{game::battle::PartnerId};
  setUpBodies(s);
  useSounds(s, introEnemies);
  setUpEffects(s);
  s.fight.map = map;
  s.fight.drops.clear();
  s.hud.numbers.clear();
  s.hud.numbersSeconds = 0.0;
  publishNumbers(s);
  publishHpBars(s);
  s.fight.fixedFight = fixedFight;
  s.leave.onScreenAtStart = s.coop.duelRival ? std::vector<std::int32_t>{} : npcsOnScreen(s);
  takeFigures(s);
  showFighters(s, 0.0);
  if (session::SessionMusic* sessionMusic = s.desc.session->music(); sessionMusic != nullptr) {
    sessionMusic->startBattle(music);
  }
  core::logInfo("{}", core::formatMessage(messages::BattleStarted, enemies, map));
  openIntro(s, std::move(introEnemies));
  return {};
}

session::BattleMusicFacts musicFactsOf(const BattleScreenState& s,
                                       const session::BattleRequest& request) {
  return battleMusicFactsOf(request, s.desc.species);
}

} // namespace battle_steps

} // namespace dwe::app
