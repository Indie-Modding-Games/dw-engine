#include <GameSession.hpp>
#include <InventoryAdapter.hpp>
#include <InventoryDefeatLoss.hpp>
#include <InventoryRules.hpp>
#include <InventoryYaml.hpp>
#include <Partner.hpp>
#include <SaveSections.hpp>
#include <SectionRules.hpp>
#include <SessionMessages.hpp>

#include <algorithm>
#include <string>
#include <utility>

namespace dwe::session {

InventoryAdapter::InventoryAdapter(InventoryAdapterDesc desc)
    : catalog_(desc.files, std::move(desc.items), std::move(desc.effects)), setAside_(*this),
      bag_(&catalog_, &setAside_), partnerUse_(&bag_, &catalog_, desc.evolution) {}

ruleset::SectionChecks InventoryAdapter::sectionChecks() const {
  return {{std::string{game::inventory::SectionName}, game::inventory::inventorySectionCheck()},
          {std::string{ItemUseSection}, checkWith(readItemUseRules)}};
}

core::Result<void> InventoryAdapter::readRules(const ruleset::Ruleset& rules) {
  if (auto loaded = catalog_.load(); !loaded) {
    return loaded;
  }
  auto section = rules.requireSection(game::inventory::SectionName);
  if (!section) {
    return std::unexpected{section.error()};
  }
  auto itemUseSection = rules.requireSection(ItemUseSection);
  if (!itemUseSection) {
    return std::unexpected{itemUseSection.error()};
  }
  auto itemUse = readItemUseRules(**itemUseSection);
  if (!itemUse) {
    return std::unexpected{itemUse.error()};
  }
  if (auto applied = bag_.applyRules(**section, *itemUse); !applied) {
    return applied;
  }
  catalog_.setUseRules(std::move(*itemUse));
  return {};
}

core::Result<void> InventoryAdapter::addSaveSections(game::save::SaveSections& sections) {
  static_assert(game::inventory::SectionVersion == 2,
                "the inventory section needs its migrations here");
  game::save::MigrationChain migrations;
  // Version 2 names the items by id instead of their number in data/items.
  migrations.add([this](core::YamlNode state) {
    return game::inventory::itemNumbersToIds(std::move(state), items());
  });
  if (auto added = sections.add(std::string{InventorySaveName}, bag_, std::move(migrations));
      !added) {
    return added;
  }
  return sections.add(std::string{ItemsSetAsideName}, setAside_);
}

core::Result<void> InventoryAdapter::startNewGame(GameSession& /*session*/) {
  if (auto started = bag_.startNewGame(); !started) {
    return started;
  }
  setAside_.reset({});
  return {};
}

core::Result<game::inventory::UseResult>
InventoryAdapter::useInBattle(assets::ItemHandle item, game::inventory::ItemEffectTarget& target) {
  if (!bag_.ready()) {
    return core::fail(std::string{messages::InventoryNotRead});
  }
  return game::inventory::useItem(bag_.inventory(), item, game::inventory::UseContext::Battle,
                                  items(), bag_.effects(), target);
}

core::Result<game::inventory::Purchase>
InventoryAdapter::buy(GameSession& session, assets::ItemHandle item, std::int32_t amount,
                      const game::inventory::StockTriggers& triggers) {
  if (!bag_.hasInventory()) {
    return core::fail(std::string{messages::InventoryNotRead});
  }
  const auto level = static_cast<std::int32_t>(session.partner().species().level);
  const game::inventory::Buyer buyer{
      .partnerIsBaby = std::ranges::contains(catalog_.useRules().shopDiscountLevels, level)};
  auto bought = game::inventory::buy(bag_.inventory(), items(), item, amount, buyer, triggers);
  if (!bought) {
    return bought;
  }
  if (bought->keyItem) {
    session.autosave().requestAutosave(game::save::AutosaveReason::KeyItem);
  }
  session.care().afterCommand();
  return bought;
}

std::vector<game::inventory::Stack> InventoryAdapter::loseOnDefeat(GameSession& session) {
  auto lost = bag_.hasInventory()
                  ? game::inventory::loseOnDefeat(bag_.inventory(), session.random())
                  : std::vector<game::inventory::Stack>{};
  if (lossListener_ && !lost.empty()) {
    lossListener_(lost);
  }
  return lost;
}

} // namespace dwe::session
