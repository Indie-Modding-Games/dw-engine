#include <CoreAssert.hpp>
#include <EvolutionAdapter.hpp>
#include <GameSession.hpp>
#include <InventoryBag.hpp>
#include <ItemCatalog.hpp>
#include <Partner.hpp>
#include <PartnerEffects.hpp>
#include <PartnerItemUse.hpp>
#include <SessionMessages.hpp>

#include <algorithm>
#include <string>
#include <string_view>

namespace dwe::session {

namespace {

using game::inventory::ItemEffect;
using game::inventory::UseContext;

// The context mods see for an item used from the bag (inventory.item_used).
constexpr std::string_view ItemUsedOnField = "field";
using game::partner::RefusalCheck;
using game::partner::Stat;
using game::partner::StatBlock;

constexpr std::int32_t Percent = 100;

StatBlock statBlockOf(const game::inventory::StatGain& gain) {
  StatBlock block;
  block[Stat::Hp] = gain.maxHp;
  block[Stat::Mp] = gain.maxMp;
  block[Stat::Offense] = gain.offense;
  block[Stat::Defense] = gain.defense;
  block[Stat::Speed] = gain.speed;
  block[Stat::Brain] = gain.brain;
  return block;
}

// The chance in 100 of a medicine's cure: a roll below `roll` under `cure` (item.c:
// handleMedicineHealing).
std::int32_t curePercent(std::int32_t cure, std::int32_t roll) {
  return roll > 0 ? cure * Percent / roll : 0;
}

} // namespace

// The partner as the inventory sees it in the field: it may refuse an item, and takes its effect.
class PartnerItemUse::PartnerTarget final : public game::inventory::ItemEffectTarget {
public:
  PartnerTarget(GameSession& session, PartnerItemUse& use) : session_(&session), use_(&use) {}

  bool accepts(const ItemEffect& effect, UseContext /*context*/) override {
    return !session_->partner().hunger().refuses(
        {.item = effect.item,
         .check = refusalCheck(effect),
         .food = effect.handler == assets::ItemHandler::Food});
  }

  void apply(const ItemEffect& effect, UseContext /*context*/) override {
    game::partner::Partner& partner = session_->partner();
    // The items that need the partner awake do nothing at 0 HP (item.c: handleHPHealingItem and
    // others).
    if (effect.consciousOnly && partner.state().stats.currentHp <= 0) {
      return;
    }
    if (effect.handler == assets::ItemHandler::Food) {
      partner.hunger().eat(foodOf(effect), session_->clock());
      return;
    }
    heal(effect);
    const bool sicknessCured = cure(effect);
    // item.c: the healing items call addHealingParticleEffect; the medicine only when
    // handleMedicineHealing cured the sickness.
    if (effect.healingParticles &&
        (!effect.healingParticles->onlyIfSicknessCured || sicknessCured)) {
      use_->pendingHealing_ = *effect.healingParticles;
    }
    applyGains(effect);
    // item.c: handleChips case 0x16: callScriptSection(0, 0x4dd, 0) while no script runs.
    if (effect.scriptSection) {
      use_->pendingSection_ = *effect.scriptSection;
    }
  }

private:
  // The item of an effect, which resolve took from data/items.
  [[nodiscard]] const assets::ItemEntry& itemOf(const ItemEffect& effect) const {
    const assets::ItemEntry* entry = use_->catalog_->items().find(effect.item);
    DWE_ASSERT(entry != nullptr);
    return *entry;
  }

  [[nodiscard]] const ItemUseRules& rules() const { return use_->catalog_->useRules(); }

  [[nodiscard]] std::int32_t partnerLevel() const {
    return static_cast<std::int32_t>(session_->partner().species().level);
  }

  // partner_impl.c: partnerWillRefuseItem.
  [[nodiscard]] RefusalCheck refusalCheck(const ItemEffect& effect) const {
    const ItemRefusalRules& refusal = rules().refusal;
    const assets::ItemEntry& item = itemOf(effect);
    if (refusal.neverTaken.contains(item) || refusesEvolution(effect)) {
      return RefusalCheck::Always;
    }
    return refusal.disciplineChecked.contains(item) ? RefusalCheck::Discipline
                                                    : RefusalCheck::FavoriteOnly;
  }

  [[nodiscard]] bool refusesEvolution(const ItemEffect& effect) const {
    if (effect.handler != assets::ItemHandler::Evolution) {
      return false;
    }
    const ItemRefusalRules& refusal = rules().refusal;
    const auto fixed =
        std::ranges::find(refusal.fixedLevelEvolutions, effect.item, &FixedLevelEvolution::item);
    if (fixed != refusal.fixedLevelEvolutions.end()) {
      return partnerLevel() != fixed->level;
    }
    if (use_->evolution_ == nullptr) {
      return false;
    }
    const auto target = use_->evolution_->parts().catalog.itemTargetLevel(effect.item);
    if (!target) {
      return false;
    }
    const std::int32_t difference = static_cast<std::int32_t>(*target) - partnerLevel();
    return std::ranges::contains(refusal.refusedLevelDifferences, difference);
  }

  void heal(const ItemEffect& effect) const {
    game::partner::Partner& partner = session_->partner();
    game::partner::PartnerStats stats = partner.state().stats;
    std::int32_t hp = effect.healing.hp;
    if (effect.revive) {
      // item.c: handleRestore adds a share of the maximum, within it.
      hp += stats.base[Stat::Hp] * effect.revive->hpPercent / Percent;
    }
    stats.currentHp = std::min(stats.currentHp + hp, stats.base[Stat::Hp]);
    stats.currentMp = std::min(stats.currentMp + effect.healing.mp, stats.base[Stat::Mp]);
    partner.growth().setStats(stats);
  }

  // Whether the medicine cured the sickness.
  [[nodiscard]] bool cure(const ItemEffect& effect) const {
    if (!effect.medicine) {
      return false;
    }
    return session_->partner().health().cure(
        {.injuryPercent = curePercent(effect.medicine->injuryCure, effect.medicine->injuryRoll),
         .sicknessPercent =
             curePercent(effect.medicine->sicknessCure, effect.medicine->sicknessRoll)});
  }

  // The lasting gains, in the original's order: stats, lifetime, tamer level, toilet, evolution.
  void applyGains(const ItemEffect& effect) const {
    game::partner::Partner& partner = session_->partner();
    if (effect.statGain) {
      partner.growth().addStatGains(statBlockOf(*effect.statGain));
    }
    if (effect.care) {
      partner.health().addLifetime(effect.care->lifetimeHours);
    }
    if (effect.tamerLevel) {
      session_->progress().addTamerLevel(effect.tamerLevel->chancePercent,
                                         effect.tamerLevel->amount);
    }
    if (effect.relievesToilet) {
      partner.toilet().usePortableToilet();
    }
    if (effect.evolution && use_->evolution_ != nullptr) {
      use_->evolution_->parts().actions.useItem(*session_, effect.item);
    }
  }

  // item.c: handleFood, and partnerHandleFoodFeed for the meals.
  [[nodiscard]] game::partner::FoodEffect foodOf(const ItemEffect& effect) const {
    const game::inventory::CareChange care = effect.care.value_or(game::inventory::CareChange{});
    return {.item = effect.item,
            .meal = rules().meals.contains(itemOf(effect)),
            .energy = care.energy,
            .tirednessRelief = care.tirednessRelief,
            .happiness = care.happiness,
            .discipline = care.discipline,
            .weight = care.weight,
            .lifetimeHours = care.lifetimeHours,
            .permanentGain = effect.statGain ? statBlockOf(*effect.statGain) : StatBlock{},
            .hpHeal = effect.healing.hp,
            .mpHeal = effect.healing.mp,
            .boost = boostOf(care.trainingBoost),
            .sicknessPercent = care.sicknessChance};
  }

  [[nodiscard]] game::partner::TrainingBoostEffect
  boostOf(const game::inventory::TrainingBoost& boost) const {
    game::partner::TrainingBoostEffect effect{
        .stats = {}, .value = boost.value, .hours = boost.hours};
    for (const Stat stat : game::partner::AllStats) {
      if ((boost.flag & rules().trainingBoostBits[stat]) != 0) {
        effect.stats.add(stat);
      }
    }
    return effect;
  }

  GameSession* session_;
  PartnerItemUse* use_;
};

PartnerItemUse::PartnerItemUse(InventoryBag* bag, const ItemCatalog* catalog,
                               EvolutionAdapter* evolution)
    : bag_(bag), catalog_(catalog), evolution_(evolution) {}

core::Result<game::inventory::UseResult> PartnerItemUse::use(GameSession& session,
                                                             assets::ItemHandle item) {
  auto offered = offer(session, item);
  if (!offered || offered->outcome != game::inventory::UseOutcome::Accepted) {
    return offered;
  }
  return give(session, item);
}

core::Result<game::inventory::UseResult> PartnerItemUse::offer(GameSession& session,
                                                               assets::ItemHandle item) {
  if (!bag_->ready()) {
    return core::fail(std::string{messages::InventoryNotRead});
  }
  PartnerTarget target{session, *this};
  auto offered = game::inventory::offerItem(bag_->inventory(), item, UseContext::Field,
                                            catalog_->items(), bag_->effects(), target);
  if (offered && offered->outcome == game::inventory::UseOutcome::Refused) {
    session.care().afterCommand();
  }
  return offered;
}

core::Result<game::inventory::UseResult> PartnerItemUse::give(GameSession& session,
                                                              assets::ItemHandle item) {
  if (!bag_->ready()) {
    return core::fail(std::string{messages::InventoryNotRead});
  }
  PartnerTarget target{session, *this};
  auto used = game::inventory::giveItem(bag_->inventory(), item, UseContext::Field,
                                        catalog_->items(), bag_->effects(), target);
  if (!used) {
    return used;
  }
  if (used->outcome == game::inventory::UseOutcome::Used && used->keyItem) {
    session.autosave().requestAutosave(game::save::AutosaveReason::KeyItem);
  }
  if (used->outcome == game::inventory::UseOutcome::Used) {
    session.hooks().itemUsed(catalog_->items().at(item).id, ItemUsedOnField);
  }
  session.care().afterCommand();
  return used;
}

} // namespace dwe::session
