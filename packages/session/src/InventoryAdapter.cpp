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

InventoryParts::InventoryParts(InventoryAdapter& owner, InventoryAdapterDesc desc)
    : catalog(desc.files, std::move(desc.items), std::move(desc.effects)), setAside(owner),
      bag(&catalog, &setAside), partnerUse(&bag, &catalog, desc.evolution) {}

InventoryAdapter::InventoryAdapter(InventoryAdapterDesc desc)
    : SystemParts(std::in_place, *this, std::move(desc)) {}

ruleset::SectionChecks InventoryAdapter::sectionChecks() const {
  return {{std::string{game::inventory::SectionName}, game::inventory::inventorySectionCheck()},
          {std::string{ItemUseSection}, checkWith(readItemUseRules)}};
}

core::Result<void> InventoryAdapter::readRules(const ruleset::Ruleset& rules) {
  if (auto loaded = parts().catalog.load(rules); !loaded) {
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
  if (auto applied = parts().bag.applyRules(**section, *itemUse); !applied) {
    return applied;
  }
  parts().catalog.setUseRules(std::move(*itemUse));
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
  if (auto added = sections.add(std::string{InventorySaveName}, parts().bag, std::move(migrations));
      !added) {
    return added;
  }
  return sections.add(std::string{ItemsSetAsideName}, parts().setAside);
}

core::Result<void> InventoryAdapter::startNewGame(GameSession& /*session*/) {
  if (auto started = parts().bag.startNewGame(); !started) {
    return started;
  }
  parts().setAside.reset({});
  return {};
}

core::Result<game::inventory::UseResult>
InventoryAdapter::useInBattle(assets::ItemHandle item, game::inventory::ItemEffectTarget& target) {
  if (!parts().bag.ready()) {
    return core::fail(std::string{messages::InventoryNotRead});
  }
  return game::inventory::useItem(parts().bag.inventory(), item,
                                  game::inventory::UseContext::Battle, items(),
                                  parts().bag.effects(), target);
}

core::Result<game::inventory::Purchase>
InventoryAdapter::buy(GameSession& session, assets::ItemHandle item, std::int32_t amount,
                      const game::inventory::StockTriggers& triggers, ShopPricing pricing) {
  if (!parts().bag.hasInventory()) {
    return core::fail(std::string{messages::InventoryNotRead});
  }
  const auto level = static_cast<std::int32_t>(session.partner().species().level);
  const game::inventory::Buyer buyer{
      .partnerIsBaby = pricing == ShopPricing::BabyDiscount &&
                       std::ranges::contains(parts().catalog.useRules().shopDiscountLevels, level)};
  auto bought =
      game::inventory::buy(parts().bag.inventory(), items(), item, amount, buyer, triggers);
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
  auto lost = parts().bag.hasInventory()
                  ? game::inventory::loseOnDefeat(parts().bag.inventory(), parts().catalog.items(),
                                                  session.random())
                  : std::vector<game::inventory::Stack>{};
  if (lossListener_ && !lost.empty()) {
    lossListener_(lost);
  }
  return lost;
}

} // namespace dwe::session
