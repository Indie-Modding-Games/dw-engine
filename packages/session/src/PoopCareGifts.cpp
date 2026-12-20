#include <CardsAdapter.hpp>
#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <Evolution.hpp>
#include <EvolutionAdapter.hpp>
#include <InventoryAdapter.hpp>
#include <InventoryCards.hpp>
#include <ItemKeeper.hpp>
#include <PlayerToolsAdapter.hpp>
#include <PoopCareGifts.hpp>
#include <StoryAdapter.hpp>

#include <algorithm>
#include <string>

namespace dwe::session {

namespace {

using game::carer::GiftPool;
using game::carer::Given;

constexpr std::string_view UnknownGiftItem = "poop care: item '{}' is not in data/items; not given";

void addMissingCards(const CardsAdapter* cards, GiftPool& pool) {
  const game::inventory::CardCollection* collection =
      cards != nullptr ? cards->collection() : nullptr;
  if (collection == nullptr) {
    return;
  }
  for (const assets::CardEntry& card : collection->table().cards) {
    if (card.index >= collection->rules().firstListed &&
        card.index <= collection->rules().lastListed && !card.digimon.empty() &&
        collection->copies(card.index) == 0) {
      pool.missingCards.push_back(card.index);
    }
  }
}

void addEvolutionItems(const PoopCareDesc& desc, GiftPool& pool) {
  if (desc.inventory == nullptr || desc.evolution == nullptr ||
      desc.evolution->parts().catalog.evolution() == nullptr || desc.story == nullptr) {
    return;
  }
  const auto& tables = desc.evolution->parts().catalog.evolution()->tables();
  for (const assets::ItemEntry& item : desc.inventory->items().entries()) {
    const auto target = tables.itemTarget(item.id);
    if (target && !desc.story->record().raised(*target)) {
      pool.evolutionItems.push_back(item.id);
    }
  }
}

} // namespace

bool PoopCareGifts::hasKit() const {
  const PoopCareDesc& desc = setup_->desc;
  if (!setup_->rules) {
    return false;
  }
  if (desc.tools != nullptr &&
      game::inventory::toolForItem(desc.tools->rules(), setup_->rules->kitItem) != nullptr) {
    return desc.tools->holdsItem(setup_->rules->kitItem);
  }
  if (desc.inventory == nullptr) {
    return false;
  }
  const auto kit = desc.inventory->items().handleOf(setup_->rules->kitItem);
  return kit && desc.inventory->inventory().totalOf(*kit) > 0;
}

bool PoopCareGifts::sellsInShop(std::string_view item) const {
  return setup_->active() && item == setup_->rules->kitItem && !hasKit();
}

std::string PoopCareGifts::cardDigimon(std::int32_t card) const {
  const CardsAdapter* adapter = setup_->desc.cards;
  if (adapter == nullptr || adapter->collection() == nullptr) {
    return {};
  }
  const auto& cards = adapter->collection()->table().cards;
  const auto found = std::ranges::find(cards, card, &assets::CardEntry::index);
  return found == cards.end() ? std::string{} : found->digimon;
}

GiftPool PoopCareGifts::giftPool() const {
  GiftPool pool;
  addMissingCards(setup_->desc.cards, pool);
  addEvolutionItems(setup_->desc, pool);
  return pool;
}

CareNotice PoopCareGifts::give(CareNotice notice) {
  for (const Given& given : notice.given) {
    if (given.card && setup_->desc.cards != nullptr) {
      if (!setup_->desc.cards->giveCopy(*given.card)) {
        notice.kept = true;
      }
    }
    if (given.item) {
      giveItem(given.item->item, given.item->count, notice.kept);
    }
  }
  return notice;
}

bool PoopCareGifts::giveItem(std::string_view item, std::int32_t count, bool& kept) {
  const PoopCareDesc& desc = setup_->desc;
  if (desc.inventory == nullptr) {
    return false;
  }
  const auto handle = desc.inventory->items().handleOf(item);
  if (!handle) {
    core::logWarning("{}", core::formatMessage(UnknownGiftItem, item));
    return false;
  }
  const auto added = desc.inventory->inventory().add(*handle, count);
  const std::int32_t left = added.refused;
  if (left <= 0) {
    return true;
  }
  kept = true;
  return desc.keeper != nullptr && desc.keeper->keep(*handle, left);
}

} // namespace dwe::session
