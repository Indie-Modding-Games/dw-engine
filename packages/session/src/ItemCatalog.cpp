#include <CoreAssert.hpp>
#include <GameSession.hpp>
#include <ItemCatalog.hpp>
#include <Partner.hpp>
#include <SessionMessages.hpp>
#include <VirtualFileSystem.hpp>

#include <string>
#include <utility>

namespace dwe::session {

ItemCatalog::ItemCatalog(const assets::VirtualFileSystem* files,
                         std::optional<assets::ItemTable> items,
                         std::optional<assets::ItemEffectTable> effects)
    : files_(files), items_(std::move(items)), effects_(std::move(effects)) {}

core::Result<void> ItemCatalog::load() {
  if (items_ && effects_) {
    return {};
  }
  if (files_ == nullptr) {
    return core::fail(std::string{messages::InventoryNeedsTables});
  }
  if (!items_) {
    auto items = assets::loadItemTable(*files_);
    if (!items) {
      return std::unexpected{items.error()};
    }
    items_ = std::move(*items);
  }
  if (!effects_) {
    auto effects = assets::loadItemEffectTable(*files_);
    if (!effects) {
      return std::unexpected{effects.error()};
    }
    effects_ = std::move(*effects);
  }
  return {};
}

const assets::ItemTable& ItemCatalog::items() const {
  DWE_ASSERT(items_.has_value());
  return *items_;
}

std::optional<std::string> ItemCatalog::favoriteFood(const GameSession& session) const {
  const std::optional<std::string>& food = session.partner().species().favoriteFood;
  if (!food || !items_) {
    return std::nullopt;
  }
  const assets::ItemEntry* entry = items_->find(*food);
  if (entry == nullptr || !useRules_.meals.contains(*entry)) {
    return std::nullopt;
  }
  return food;
}

} // namespace dwe::session
