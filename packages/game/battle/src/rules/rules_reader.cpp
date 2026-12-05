#include <BattleMessages.hpp>
#include <BattleRules.hpp>
#include <BattleStrategies.hpp>
#include <CoreYaml.hpp>
#include <EntryClass.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <initializer_list>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "rules/value_reader.hpp"

namespace dwe::game::battle {

namespace {

StrategyNames readStrategies(ValueReader& in, const YamlNode& node) {
  if (!in.group(node, "strategies", {"partner_ai", "enemy_ai", "damage", "obedience"})) {
    return {};
  }
  return {.partnerAi = in.text(node, "partner_ai"),
          .enemyAi = in.text(node, "enemy_ai"),
          .damage = in.text(node, "damage"),
          .obedience = in.text(node, "obedience")};
}

LimitRules readLimits(ValueReader& in, const YamlNode& node) {
  if (!in.group(node, "limits", {"max_enemies", "pending_damage_cap", "stat_cap"})) {
    return {};
  }
  return {.maxEnemies = in.positive(node, "max_enemies"),
          .pendingDamageCap = in.positive(node, "pending_damage_cap"),
          .statCap = in.positive(node, "stat_cap")};
}

std::vector<DamageTickStep> readDamageTick(ValueReader& in, const YamlNode& node) {
  std::vector<DamageTickStep> steps;
  for (const YamlNode& item : in.yaml().sequence(node, "damage_tick")) {
    if (!in.group(item, "a damage_tick step", {"above", "amount"})) {
      break;
    }
    steps.push_back({.above = in.count(item, "above"), .amount = in.positive(item, "amount")});
  }
  return steps;
}

AffinityMap readAffinityMap(ValueReader& in, const YamlNode& node, std::string_view what) {
  AffinityMap map;
  if (!node.isMapping()) {
    in.yaml().fail(node, messages::formatMessage(messages::NotAffinityKey, what));
    return map;
  }
  for (const core::YamlEntry& entry : node.entries()) {
    std::int32_t affinity = 0;
    const auto parsed =
        std::from_chars(entry.key.data(), entry.key.data() + entry.key.size(), affinity);
    if (parsed.ec != std::errc{} || parsed.ptr != entry.key.data() + entry.key.size()) {
      in.yaml().fail(entry.value, messages::formatMessage(messages::NotAffinityKey, entry.key));
      break;
    }
    map.emplace_back(affinity, in.yaml().integer<std::int32_t>(entry.value));
  }
  return map;
}

AffinityRules readAffinity(ValueReader& in, const YamlNode& node) {
  AffinityRules affinity;
  if (!in.group(node, "affinity", {"factors", "empty_slot", "move_weight_bonus", "target_score"})) {
    return affinity;
  }
  const std::span<const YamlNode> rows =
      in.yaml().sequence(in.field(node, "factors"), "factors", SpecialCount);
  for (std::size_t row = 0; row < rows.size(); ++row) {
    const std::span<const YamlNode> cells =
        in.yaml().sequence(rows[row], "a row of factors", SpecialCount);
    for (std::size_t column = 0; column < cells.size(); ++column) {
      affinity.factors.at(row).at(column) = in.yaml().integer<std::int32_t>(cells[column]);
    }
  }
  affinity.emptySlot = in.positive(node, "empty_slot");
  affinity.moveWeightBonus =
      readAffinityMap(in, in.field(node, "move_weight_bonus"), "move_weight_bonus");
  affinity.targetScore = readAffinityMap(in, in.field(node, "target_score"), "target_score");
  return affinity;
}

BuffUseRules readBuffUses(ValueReader& in, const YamlNode& node) {
  BuffUseRules uses;
  if (!in.group(node, "buff_uses", {"per_brain", "base", "tiers"})) {
    return uses;
  }
  uses.perBrain = in.positive(node, "per_brain");
  uses.base = in.count(node, "base");
  for (const YamlNode& item : in.yaml().sequence(in.field(node, "tiers"), "tiers")) {
    if (!in.group(item, "a buff_uses tier", {"brain", "uses"})) {
      break;
    }
    uses.tiers.push_back({.brain = in.count(item, "brain"), .uses = in.count(item, "uses")});
  }
  return uses;
}

MoveRules readMoves(ValueReader& in, const YamlNode& node) {
  MoveRules moves;
  if (!in.group(node, "moves",
                {"mp_cost_multiplier", "finisher_first_index", "finisher_last_index",
                 "learnable_below_index", "counter", "flattened_shot", "speed_reserve_floor",
                 "shared_cooldown_frames", "buffs", "buff_uses", "learned_together"},
                // slot_techniques is the species table's (ruleset: loadPatchedDigimonTable).
                {"finisher_ids", "learnable_ids", "slot_techniques"})) {
    return moves;
  }
  moves.mpCostMultiplier = in.positive(node, "mp_cost_multiplier");
  const std::int32_t finisherFirst = in.count(node, "finisher_first_index");
  const std::int32_t finisherLast = in.count(node, "finisher_last_index");
  in.ordered(node, "finisher_first_index", finisherFirst, "finisher_last_index", finisherLast);
  moves.finishers.ranges = {{.from = finisherFirst, .to = finisherLast}};
  moves.learnable.below = in.count(node, "learnable_below_index");
  if (const YamlNode* ids = node.find("finisher_ids")) {
    assets::readEntryIds(in.yaml(), *ids, "finisher_ids", moves.finishers);
  }
  if (const YamlNode* ids = node.find("learnable_ids")) {
    assets::readEntryIds(in.yaml(), *ids, "learnable_ids", moves.learnable);
  }
  moves.counter = in.text(node, "counter");
  moves.flattenedShot = in.text(node, "flattened_shot");
  moves.speedReserveFloor = in.any(node, "speed_reserve_floor");
  moves.sharedCooldownFrames = in.count(node, "shared_cooldown_frames");
  for (const YamlNode& item : in.yaml().sequence(in.field(node, "buffs"), "buffs")) {
    if (!in.group(item, "a buff", {"move", "offense", "defense", "speed"})) {
      break;
    }
    moves.buffs.push_back({.move = in.text(item, "move"),
                           .offense = in.percent(item, "offense"),
                           .defense = in.percent(item, "defense"),
                           .speed = in.percent(item, "speed")});
  }
  moves.buffUses = readBuffUses(in, in.field(node, "buff_uses"));
  for (const YamlNode& pair :
       in.yaml().sequence(in.field(node, "learned_together"), "learned_together")) {
    const std::span<const YamlNode> both = in.yaml().sequence(pair, "a pair learned together", 2);
    if (both.size() == 2) {
      moves.learnedTogether.emplace_back(in.yaml().text(both[0]), in.yaml().text(both[1]));
    }
  }
  return moves;
}

SpeedReserveRules readSpeedReserve(ValueReader& in, const YamlNode& node) {
  if (!in.group(node, "speed_reserve",
                {"start", "cap", "gain_every_frames", "gain_per_speed", "gain_base"})) {
    return {};
  }
  return {.start = in.any(node, "start"),
          .cap = in.positive(node, "cap"),
          .gainEveryFrames = in.positive(node, "gain_every_frames"),
          .gainPerSpeed = in.positive(node, "gain_per_speed"),
          .gainBase = in.count(node, "gain_base")};
}

PacingRules readPacing(ValueReader& in, const YamlNode& node) {
  if (!in.group(node, "pacing",
                {"after_attack_frames", "no_move_frames", "ranged_patience_frames",
                 "ranged_band_percent", "flattened_shot_every_frames", "flattened_shot_frames",
                 "flattened_shot_release_frame", "flattened_shot_speed",
                 "flattened_shot_life_frames", "flattened_shot_half_width",
                 "flattened_shot_half_height"})) {
    return {};
  }
  PacingRules pacing{.afterAttackFrames = in.count(node, "after_attack_frames"),
                     .noMoveFrames = in.count(node, "no_move_frames"),
                     .rangedPatienceFrames = in.count(node, "ranged_patience_frames"),
                     .rangedBandPercent = in.percent(node, "ranged_band_percent"),
                     .flattenedShotEveryFrames = in.positive(node, "flattened_shot_every_frames"),
                     .flattenedShotFrames = in.positive(node, "flattened_shot_frames"),
                     .flattenedShotReleaseFrame = in.count(node, "flattened_shot_release_frame"),
                     .flattenedShotSpeed = in.positive(node, "flattened_shot_speed"),
                     .flattenedShotLifeFrames = in.positive(node, "flattened_shot_life_frames"),
                     .flattenedShotHalfWidth = in.count(node, "flattened_shot_half_width"),
                     .flattenedShotHalfHeight = in.count(node, "flattened_shot_half_height")};
  if (in.yaml().ok() && pacing.flattenedShotReleaseFrame >= pacing.flattenedShotFrames) {
    in.yaml().fail(node, messages::ShotAfterAttack);
  }
  return pacing;
}

DistanceBand readBand(ValueReader& in, const YamlNode& node, std::string_view what) {
  if (!in.group(node, what, {"near_squared", "far_squared"})) {
    return {};
  }
  return {.nearSquared = in.count64(node, "near_squared"),
          .farSquared = in.count64(node, "far_squared")};
}

SpacingRules readSpacing(ValueReader& in, const YamlNode& node) {
  if (!in.group(node, "spacing",
                {"contact_margin", "standing", "walking", "keep_away_margin_squared",
                 "keep_away_walking_squared"})) {
    return {};
  }
  return {.contactMargin = in.count(node, "contact_margin"),
          .standing = readBand(in, in.field(node, "standing"), "standing"),
          .walking = readBand(in, in.field(node, "walking"), "walking"),
          .keepAwayMarginSquared = in.count64(node, "keep_away_margin_squared"),
          .keepAwayWalkingSquared = in.count64(node, "keep_away_walking_squared")};
}

CommandDelayRules readCommandDelay(ValueReader& in, const YamlNode& node) {
  if (!in.group(node, "command_delay",
                {"low_discipline_below", "low_base", "low_divisor", "high_base", "high_divisor",
                 "high_scale"})) {
    return {};
  }
  return {.lowDisciplineBelow = in.count(node, "low_discipline_below"),
          .lowBase = in.count(node, "low_base"),
          .lowDivisor = in.positive(node, "low_divisor"),
          .highBase = in.count(node, "high_base"),
          .highDivisor = in.positive(node, "high_divisor"),
          .highScale = in.count(node, "high_scale")};
}

ObedienceRules readObedience(ValueReader& in, const YamlNode& node) {
  if (!in.group(node, "obedience",
                {"brain_below", "roll_brain_divisor", "roll_period_frames", "partner_chance_base",
                 "enemy_chance_brain", "enemy_chance_divisor", "idle_frames", "retarget_chances",
                 "enemy_follow_attacker_percent", "command_delay"})) {
    return {};
  }
  return {.brainBelow = in.count(node, "brain_below"),
          .rollBrainDivisor = in.positive(node, "roll_brain_divisor"),
          .rollPeriodFrames = in.positive(node, "roll_period_frames"),
          .partnerChanceBase = in.count(node, "partner_chance_base"),
          .enemyChanceBrain = in.count(node, "enemy_chance_brain"),
          .enemyChanceDivisor = in.positive(node, "enemy_chance_divisor"),
          .idleFrames = in.positive(node, "idle_frames"),
          .retargetChances = in.numbers<4>(node, "retarget_chances", true),
          .enemyFollowAttackerPercent = in.percent(node, "enemy_follow_attacker_percent"),
          .commandDelay = readCommandDelay(in, in.field(node, "command_delay"))};
}

constexpr std::array<std::pair<std::string_view, MenuEntry>, 9> MenuEntryNames{{
    {"finisher", MenuEntry::Finisher},
    {"flee", MenuEntry::Flee},
    {"your_call", MenuEntry::YourCall},
    {"attack", MenuEntry::Attack},
    {"moderate", MenuEntry::Moderate},
    {"distance", MenuEntry::Distance},
    {"defend", MenuEntry::Defend},
    {"change", MenuEntry::Change},
    {"techniques", MenuEntry::Techniques},
}};

std::vector<MenuTier> readTiers(ValueReader& in, const YamlNode& list) {
  std::vector<MenuTier> menus;
  for (const YamlNode& item : in.yaml().sequence(list, "menus")) {
    if (!in.group(item, "a menu", {"brain", "commands"})) {
      break;
    }
    MenuTier tier{.brain = in.count(item, "brain"), .entries = {}};
    for (const YamlNode& entry : in.yaml().sequence(in.field(item, "commands"), "commands")) {
      const std::string name = in.yaml().text(entry);
      const auto found = std::ranges::find(MenuEntryNames, std::string_view{name},
                                           &std::pair<std::string_view, MenuEntry>::first);
      if (found == MenuEntryNames.end()) {
        in.yaml().fail(entry, messages::formatMessage(messages::UnknownMenuEntry, name));
        break;
      }
      tier.entries.push_back(found->second);
    }
    const bool sorted = menus.empty() ? tier.brain == 0 : menus.back().brain < tier.brain;
    if (in.yaml().ok() && !sorted) {
      in.yaml().fail(item, messages::MenusNotSorted);
    }
    menus.push_back(std::move(tier));
  }
  return menus;
}

struct Menus {
  std::vector<MenuTier> battle;
  std::vector<MenuTier> versus;
};

Menus readMenus(ValueReader& in, const YamlNode& node) {
  if (!in.group(node, "commands", {"menus"}, {"versus_menus"})) {
    return {};
  }
  Menus menus{.battle = readTiers(in, in.field(node, "menus")), .versus = {}};
  if (node.find("versus_menus") != nullptr) {
    menus.versus = readTiers(in, in.field(node, "versus_menus"));
  }
  return menus;
}

ItemThrowRules readItemThrow(ValueReader& in, const YamlNode& node) {
  if (!in.group(node, "item_throw", {"release_frame", "flight_frames"})) {
    return {};
  }
  return {.releaseFrame = in.count(node, "release_frame"),
          .flightFrames = in.positive(node, "flight_frames")};
}

HudRules readHud(ValueReader& in, const YamlNode& node) {
  if (!in.group(node, "hud",
                {"enemy_hp_bar_frames", "end_count_delay_frames", "end_wait_frames"})) {
    return {};
  }
  return {.enemyHpBarFrames = in.positive(node, "enemy_hp_bar_frames"),
          .endCountDelayFrames = in.count(node, "end_count_delay_frames"),
          .endWaitFrames = in.count(node, "end_wait_frames")};
}

TimingRules readTiming(ValueReader& in, const YamlNode& node) {
  if (!in.group(node, "timing",
                {"attack_frames", "hit_frame", "hit_reaction_frames", "block_animation_frames",
                 "faint_frames", "walk_speed", "projectile_speed", "arena_radius",
                 "combat_area_width", "combat_area_height", "combat_area_corner_height",
                 "retreat_step", "retreat_radius", "retreat_trail_area_width",
                 "retreat_trail_area_height", "retreat_entry_area_width",
                 "retreat_entry_area_height"})) {
    return {};
  }
  TimingRules timing{.attackFrames = in.positive(node, "attack_frames"),
                     .hitFrame = in.count(node, "hit_frame"),
                     .hitReactionFrames = in.count(node, "hit_reaction_frames"),
                     .blockAnimationFrames = in.count(node, "block_animation_frames"),
                     .faintFrames = in.positive(node, "faint_frames"),
                     .walkSpeed = in.positive(node, "walk_speed"),
                     .projectileSpeed = in.positive(node, "projectile_speed"),
                     .arenaRadius = in.positive(node, "arena_radius"),
                     .combatAreaWidth = in.positive(node, "combat_area_width"),
                     .combatAreaHeight = in.positive(node, "combat_area_height"),
                     .combatAreaCornerHeight = in.count(node, "combat_area_corner_height"),
                     .retreatStep = in.positive(node, "retreat_step"),
                     .retreatRadius = in.count(node, "retreat_radius"),
                     .retreatTrailAreaWidth = in.positive(node, "retreat_trail_area_width"),
                     .retreatTrailAreaHeight = in.positive(node, "retreat_trail_area_height"),
                     .retreatEntryAreaWidth = in.positive(node, "retreat_entry_area_width"),
                     .retreatEntryAreaHeight = in.positive(node, "retreat_entry_area_height")};
  if (in.yaml().ok() && timing.hitFrame >= timing.attackFrames) {
    in.yaml().fail(node, messages::HitAfterAttack);
  }
  return timing;
}

// The optional `effects` group: without it every species is its own original type.
EffectRules readEffects(ValueReader& in, const YamlNode& root) {
  EffectRules effects;
  const YamlNode* node = root.find("effects");
  if (node == nullptr || !in.group(*node, "effects", {"original_types"})) {
    return effects;
  }
  const YamlNode& types = in.field(*node, "original_types");
  if (!types.isMapping()) {
    in.yaml().fail(types, messages::formatMessage(messages::NotSpeciesMap, "original_types"));
    return effects;
  }
  for (const core::YamlEntry& entry : types.entries()) {
    effects.originalTypes.emplace(entry.key, in.yaml().text(entry.value));
  }
  return effects;
}

void checkEnemyFactors(YamlReader& reader, const YamlNode& node, const BattleRules& rules) {
  if (reader.ok() &&
      std::cmp_not_equal(rules.rewards.enemyFactors.size(), rules.limits.maxEnemies)) {
    reader.fail(node, messages::NoEnemyFactors);
  }
}

} // namespace

core::Result<BattleRules> readBattleRules(const ruleset::Section& section) {
  YamlReader reader;
  ValueReader in{reader};
  const YamlNode& root = section.node;
  if (!in.group(root, messages::SectionText,
                {"strategies",    "limits",    "damage_tick", "affinity",   "moves",
                 "speed_reserve", "pacing",    "spacing",     "obedience",  "commands",
                 "partner_ai",    "enemy_ai",  "hit",         "damage",     "status",
                 "finisher",      "condition", "ending",      "item_throw", "hud",
                 "consequences",  "rewards",   "joining",     "timing",     "quirks"},
                {"effects", "versus", "coop_scaling", "folder", "enemy_difficulty"})) {
    return std::unexpected{reader.error(section.file)};
  }
  BattleRules rules{};
  rules.strategies = readStrategies(in, in.field(root, "strategies"));
  rules.limits = readLimits(in, in.field(root, "limits"));
  rules.damageTick = readDamageTick(in, in.field(root, "damage_tick"));
  rules.affinity = readAffinity(in, in.field(root, "affinity"));
  rules.moves = readMoves(in, in.field(root, "moves"));
  rules.speedReserve = readSpeedReserve(in, in.field(root, "speed_reserve"));
  rules.pacing = readPacing(in, in.field(root, "pacing"));
  rules.spacing = readSpacing(in, in.field(root, "spacing"));
  rules.obedience = readObedience(in, in.field(root, "obedience"));
  rules.partnerAi = readPartnerAi(in, in.field(root, "partner_ai"));
  rules.enemyAi = readEnemyAi(in, in.field(root, "enemy_ai"));
  rules.hit = readHit(in, in.field(root, "hit"));
  rules.damage = readDamage(in, in.field(root, "damage"));
  rules.status = readStatus(in, in.field(root, "status"));
  rules.finisher = readFinisher(in, in.field(root, "finisher"));
  rules.condition = readCondition(in, in.field(root, "condition"));
  rules.ending = readEnding(in, in.field(root, "ending"));
  rules.itemThrow = readItemThrow(in, in.field(root, "item_throw"));
  rules.hud = readHud(in, in.field(root, "hud"));
  rules.consequences = readConsequences(in, in.field(root, "consequences"));
  rules.rewards = readRewards(in, in.field(root, "rewards"));
  rules.joining = readJoining(in, in.field(root, "joining"));
  rules.timing = readTiming(in, in.field(root, "timing"));
  rules.effects = readEffects(in, root);
  if (root.find("versus") != nullptr) {
    rules.versus = readVersus(in, in.field(root, "versus"));
  }
  if (root.find("coop_scaling") != nullptr) {
    rules.coopScaling = readCoopScaling(in, in.field(root, "coop_scaling"));
  }
  if (root.find("folder") != nullptr) {
    rules.folder = readFolder(in, in.field(root, "folder"));
  }
  if (root.find("enemy_difficulty") != nullptr) {
    rules.enemyDifficulty = readEnemyDifficulty(in, in.field(root, "enemy_difficulty"));
  }
  Menus menus = readMenus(in, in.field(root, "commands"));
  rules.menus = std::move(menus.battle);
  rules.versusMenus = std::move(menus.versus);
  checkEnemyFactors(reader, in.field(root, "rewards"), rules);
  rules.quirks = ruleset::readQuirks(reader, in.field(root, ruleset::QuirksKey),
                                     {quirk::CommandDelayDiscarded, quirk::ScriptedEnemiesFreeMp,
                                      quirk::ScriptedBattleEveryoneJoins});
  return reader.finish(std::move(rules), section.file);
}

core::Result<BattleRules> readBattleRules(const ruleset::Ruleset& ruleset) {
  auto section = ruleset.requireSection(SectionName);
  if (!section) {
    return std::unexpected{section.error()};
  }
  return readBattleRules(**section);
}

core::Result<void> checkBattleSectionWith(const ruleset::Section& section,
                                          const BattleStrategyRegistries& registries) {
  auto rules = readBattleRules(section);
  if (!rules) {
    return std::unexpected{rules.error()};
  }
  return checkStrategyNames(registries, section);
}

core::Result<void> checkBattleSection(const ruleset::Section& section) {
  return checkBattleSectionWith(section, BattleStrategyRegistries{});
}

std::int32_t affinityOf(const AffinityRules& affinity, std::int32_t moveSpecial,
                        std::int32_t defenderSpecial) {
  const auto inTable = [](std::int32_t special) {
    return special >= 0 && std::cmp_less(special, SpecialCount);
  };
  if (!inTable(moveSpecial) || !inTable(defenderSpecial)) {
    return affinity.emptySlot;
  }
  return affinity.factors.at(static_cast<std::size_t>(moveSpecial))
      .at(static_cast<std::size_t>(defenderSpecial));
}

std::int32_t mapAffinity(const AffinityMap& map, std::int32_t affinity) {
  const auto found =
      std::ranges::find(map, affinity, &std::pair<std::int32_t, std::int32_t>::first);
  return found == map.end() ? 0 : found->second;
}

} // namespace dwe::game::battle
