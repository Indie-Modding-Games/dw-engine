#include <BattleAdapter.hpp>
#include <BattleMessages.hpp>
#include <InventoryAdapter.hpp>
#include <ItemEffect.hpp>
#include <SessionMessages.hpp>

#include <optional>
#include <string>

namespace dwe::session {

namespace {

// What an item of the inventory does once thrown in battle (item.c, with GAME_STATE 1).
game::battle::ThrownItem thrownItemOf(const game::inventory::ItemEffect& effect) {
  game::battle::ThrownItem item;
  item.hp = effect.healing.hp;
  item.mp = effect.healing.mp;
  if (effect.revive) {
    item.reviveHpPercent = effect.revive->hpPercent;
  }
  item.curesStatus = effect.battleStatusCure.has_value();
  item.cureRings = effect.battleStatusCure == 1;
  item.protects = effect.protects;
  if (effect.battleBoost) {
    const game::inventory::BattleBoost& boost = *effect.battleBoost;
    item.boost = game::battle::StatBoost{.offense = boost.offense,
                                         .defense = boost.defense,
                                         .speed = boost.speed,
                                         .limitPercent = boost.limitPercent,
                                         .limitCap = boost.limitCap};
  }
  item.consciousOnly = effect.consciousOnly;
  // The medicines raise them only when they cure the sickness, which a throw never does.
  if (effect.healingParticles && !effect.healingParticles->onlyIfSicknessCured) {
    item.healingParticles = true;
    item.healingRing = effect.healingParticles->ring;
  }
  return item;
}

// The partner in battle as the inventory sees it: it never refuses, and the effect goes with the
// tamer's throw.
class ThrowTarget final : public game::inventory::ItemEffectTarget {
public:
  explicit ThrowTarget(game::battle::Battle& battle) : battle_(&battle) {}
  ThrowTarget(game::battle::Battle& battle, game::battle::FighterId thrower,
              game::battle::FighterId target)
      : battle_(&battle), thrower_(thrower), target_(target) {}

  bool accepts(const game::inventory::ItemEffect& /*effect*/,
               game::inventory::UseContext /*context*/) override {
    return true;
  }

  void apply(const game::inventory::ItemEffect& effect,
             game::inventory::UseContext /*context*/) override {
    thrown_ = thrower_ ? battle_->throwItem(thrownItemOf(effect), *thrower_, target_)
                       : battle_->throwItem(thrownItemOf(effect));
  }

  [[nodiscard]] const core::Result<void>& thrown() const { return thrown_; }

private:
  game::battle::Battle* battle_;
  std::optional<game::battle::FighterId> thrower_;
  game::battle::FighterId target_ = game::battle::PartnerId;
  core::Result<void> thrown_;
};

// Uses the item on the target from the bag, failing when the throw itself failed.
core::Result<game::inventory::UseResult> throwAt(InventoryAdapter& inventory,
                                                 assets::ItemHandle item, ThrowTarget& target) {
  auto used = inventory.useInBattle(item, target);
  if (used && !target.thrown()) {
    return std::unexpected{target.thrown().error()};
  }
  return used;
}

} // namespace

core::Result<game::inventory::UseResult> BattleAdapter::throwItem(game::battle::Battle& battle,
                                                                  assets::ItemHandle item) const {
  if (inventory_ == nullptr) {
    return core::fail(std::string{messages::BattleWithoutBag});
  }
  if (!battle.bagAvailable()) {
    return core::fail(std::string{game::battle::messages::BagUnavailable});
  }
  ThrowTarget target{battle};
  return throwAt(*inventory_, item, target);
}

core::Result<game::inventory::UseResult>
BattleAdapter::throwItem(game::battle::Battle& battle, assets::ItemHandle item,
                         game::battle::FighterId thrower, game::battle::FighterId target) const {
  if (inventory_ == nullptr) {
    return core::fail(std::string{messages::BattleWithoutBag});
  }
  if (!battle.bagAvailableFor(thrower)) {
    return core::fail(std::string{game::battle::messages::BagUnavailable});
  }
  ThrowTarget aimed{battle, thrower, target};
  return throwAt(*inventory_, item, aimed);
}

} // namespace dwe::session
