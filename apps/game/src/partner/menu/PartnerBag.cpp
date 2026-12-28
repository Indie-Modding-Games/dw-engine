#include "partner/menu/PartnerBag.hpp"

#include <BagView.hpp>
#include <CommandId.hpp>
#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <DigimonTable.hpp>
#include <EvolutionAdapter.hpp>
#include <Inventory.hpp>
#include <InventoryBagMenu.hpp>
#include <NameKeys.hpp>
#include <PartnerStatusView.hpp>
#include <PartnerTraitsView.hpp>
#include <TechniquePages.hpp>
#include <WeatherCare.hpp>

#include <charconv>
#include <cstdint>

#include "bag_slots.hpp"
#include "care/field/CareMenu.hpp"
#include "core/ui/Messages.hpp"

namespace dwe::app {
namespace {

// The keys of what a command on the bag did, with {name} the item's name.
constexpr std::string_view UsedKey = "partner_menu.bag_result.used";
constexpr std::string_view RefusedKey = "partner_menu.bag_result.refused";
constexpr std::string_view NotUsableHereKey = "partner_menu.bag_result.not_usable_here";
constexpr std::string_view NotInBagKey = "partner_menu.bag_result.not_in_bag";
constexpr std::string_view UselessKey = "partner_menu.bag_result.useless";
constexpr std::string_view MovedKey = "partner_menu.bag_result.moved";
constexpr std::string_view DroppedKey = "partner_menu.bag_result.dropped";
constexpr std::string_view SortedKey = "partner_menu.bag_result.sorted";
constexpr std::string_view FailedKey = "partner_menu.bag_result.failed";

// The weather the partner likes and dislikes, by kind name; empty with the option off.
constexpr std::string_view PartnerWeatherLikesSetting = "partner.weather.likes";
constexpr std::string_view PartnerWeatherDislikesSetting = "partner.weather.dislikes";

std::string kindNameOf(game::weather::WeatherKind kind) {
  return kind == game::weather::WeatherKind::None
             ? std::string{}
             : std::string{game::weather::weatherKindName(kind)};
}

void addWeatherLikes(screens::ScreenSettings& settings, const PartnerMenuDesc& desc) {
  const auto likes =
      desc.weatherCare != nullptr ? desc.weatherCare->partnerLikes(*desc.session) : std::nullopt;
  const game::weather::WeatherLikes shown = likes.value_or(game::weather::WeatherLikes{});
  settings.push_back(
      {.name = std::string{PartnerWeatherLikesSetting}, .value = kindNameOf(shown.likes)});
  settings.push_back(
      {.name = std::string{PartnerWeatherDislikesSetting}, .value = kindNameOf(shown.dislikes)});
}

} // namespace

std::string_view bagResultKeyOf(game::inventory::UseOutcome outcome) {
  switch (outcome) {
  case game::inventory::UseOutcome::Used:
  case game::inventory::UseOutcome::Accepted:
    return UsedKey;
  case game::inventory::UseOutcome::Refused:
    return RefusedKey;
  case game::inventory::UseOutcome::NotUsableHere:
    return NotUsableHereKey;
  case game::inventory::UseOutcome::NotInBag:
    return NotInBagKey;
  case game::inventory::UseOutcome::Useless:
    return UselessKey;
  }
  return FailedKey;
}

std::optional<std::size_t> parseBagNumber(std::string_view text) {
  std::size_t slot = 0;
  const auto [rest, error] = std::from_chars(text.data(), text.data() + text.size(), slot);
  if (error != std::errc{} || rest != text.data() + text.size()) {
    return std::nullopt;
  }
  return slot;
}

screens::ScreenSettings partnerStatusOf(const PartnerMenuDesc& desc) {
  if (!desc.session->playing()) {
    return {};
  }
  const auto* catalog = desc.battle != nullptr ? &desc.battle->tables().catalog() : nullptr;
  const screens::NameKeys names{desc.species, &desc.inventory->items(), catalog};
  auto view = screens::partnerStatusViewOf(desc.session->care().partnerView(), names);
  if (desc.species != nullptr) {
    if (const auto* species = desc.species->find(desc.session->partner().state().species)) {
      screens::setProfileSpecies(view, *species, desc.session->partner().species().sleepPattern);
    }
  }
  screens::setFavoriteFood(view, desc.inventory->parts().catalog.favoriteFood(*desc.session),
                           names);
  if (const auto* evolution =
          desc.evolution != nullptr ? desc.evolution->parts().catalog.evolution() : nullptr;
      evolution != nullptr) {
    if (const auto form = evolution->tables().find(desc.session->partner().state().species)) {
      view.life.evolutionCheckHours = evolution->checkHoursFor(*form);
    }
  }
  screens::TechniquePagesView pages;
  if (catalog != nullptr) {
    if (auto partner = desc.battle->fighters().partnerCombatant(*desc.session); partner) {
      view.techniques = screens::equippedTechniqueViewsOf(*partner, *catalog, names);
      // The fighter carries the ruleset's partner type (a species with no table type).
      view.traits.type = static_cast<std::int32_t>(partner->type);
      if (const auto* species = desc.battle->tables().species().rowOf(partner->species)) {
        screens::setTechniqueChoices(view, *species, desc.battle->moveBook().moves(), *catalog,
                                     partner->moveVariants, names);
        pages = screens::techniquePagesViewOf(desc.battle->tables().rules().affinity.added,
                                              {.species = species,
                                               .moves = &desc.battle->moveBook().moves(),
                                               .catalog = catalog,
                                               .variants = &partner->moveVariants,
                                               .names = &names});
      }
    }
  }
  screens::ScreenSettings settings = screens::settingsOf(view);
  screens::addTechniquePageSettings(settings, pages);
  const bool traitsOn =
      desc.session->rules().store().current().section(ruleset::TraitsSection) != nullptr;
  screens::addTraitSettings(settings, screens::partnerTraitsViewOf(
                                          traitsOn, desc.session->partner().traits().held, names));
  addWeatherLikes(settings, desc);
  return settings;
}

void PartnerBag::publish() const {
  if (!desc_->session->playing()) {
    return;
  }
  const screens::NameKeys names{desc_->species, &desc_->inventory->items(), nullptr};
  screens::publish(*desc_->ui, partnerStatusOf(*desc_), screens::PartnerRevisionSetting);
  screens::publish(
      *desc_->ui,
      screens::settingsOf(screens::bagViewOf(
          desc_->inventory->inventory(), desc_->inventory->items(), names, context_,
          desc_->inventory->parts().catalog.favoriteFood(*desc_->session),
          desc_->inventory->parts().bag.ready() ? &desc_->inventory->parts().bag.effects()
                                                : nullptr)),
      screens::BagRevisionSetting);
}

void PartnerBag::result(std::string_view key, std::optional<assets::ItemHandle> item) const {
  const screens::NameKeys names{desc_->species, &desc_->inventory->items(), nullptr};
  desc_->ui->setSetting(BagResultItemSetting, item ? names.item(*item) : std::string{});
  desc_->ui->setSetting(screens::BagResultSetting, std::string{key});
  publish();
}

void PartnerBag::use(double value) const {
  const std::optional<assets::ItemHandle> inSlot =
      itemAt(desc_->inventory->inventory().slots(), slotOf(value));
  if (!inSlot) {
    result(NotInBagKey, std::nullopt);
    return;
  }
  const assets::ItemHandle item = *inSlot;
  if (desc_->feed != nullptr && desc_->feed->canStart()) {
    feed(item);
    return;
  }
  auto used = desc_->inventory->parts().partnerUse.use(*desc_->session, item);
  if (!used) {
    core::logWarning("{}", core::formatMessage(messages::BagCommandFailed,
                                               contract::commandName(contract::CommandId::BagUse),
                                               used.error().message));
    result(FailedKey, item);
    return;
  }
  result(bagResultKeyOf(used->outcome), item);
}

void PartnerBag::feed(assets::ItemHandle item) const {
  auto started = desc_->feed->start(item);
  if (!started) {
    core::logWarning("{}", core::formatMessage(messages::BagCommandFailed,
                                               contract::commandName(contract::CommandId::BagUse),
                                               started.error().message));
    result(FailedKey, item);
    return;
  }
  if (*started == game::inventory::UseOutcome::Accepted ||
      *started == game::inventory::UseOutcome::Refused) {
    // inventory.c: tickInventoryUI: the menu closes as the partner comes for the item.
    desc_->ui->hide(PartnerMenuDocument);
    desc_->ui->hide(CareMenuDocument);
    return;
  }
  result(bagResultKeyOf(*started), item);
}

void PartnerBag::move(const std::string& text) const {
  const std::size_t separator = text.find(BagMoveSeparator);
  const std::optional<std::size_t> from =
      separator == std::string::npos ? std::nullopt
                                     : parseBagNumber(std::string_view{text}.substr(0, separator));
  const std::optional<std::size_t> to =
      separator == std::string::npos ? std::nullopt
                                     : parseBagNumber(std::string_view{text}.substr(separator + 1));
  if (!from || !to) {
    core::logWarning("{}", core::formatMessage(messages::BadBagMove, text));
    result(FailedKey, std::nullopt);
    return;
  }
  const std::optional<assets::ItemHandle> item =
      itemAt(desc_->inventory->inventory().slots(), from);
  if (auto moved = game::inventory::moveSlot(desc_->inventory->inventory(), *from, *to); !moved) {
    core::logWarning("{}", core::formatMessage(messages::BagCommandFailed,
                                               contract::commandName(contract::CommandId::BagMove),
                                               moved.error().message));
    result(FailedKey, item);
    return;
  }
  result(MovedKey, item);
}

void PartnerBag::drop(double value) const {
  const std::optional<std::size_t> slot = slotOf(value);
  const std::optional<assets::ItemHandle> inSlot =
      itemAt(desc_->inventory->inventory().slots(), slot);
  if (!slot || !inSlot) {
    result(NotInBagKey, std::nullopt);
    return;
  }
  const assets::ItemHandle item = *inSlot;
  if (auto dropped = game::inventory::discardSlot(desc_->inventory->inventory(), *slot,
                                                  desc_->inventory->items(),
                                                  game::inventory::UseContext::Field);
      !dropped) {
    core::logWarning("{}", core::formatMessage(messages::BagCommandFailed,
                                               contract::commandName(contract::CommandId::BagDrop),
                                               dropped.error().message));
    result(FailedKey, item);
    return;
  }
  result(DroppedKey, item);
}

void PartnerBag::sort(double value) const {
  const std::optional<std::size_t> mode = slotOf(value);
  if (!mode) {
    result(FailedKey, std::nullopt);
    return;
  }
  if (auto sorted =
          game::inventory::sortBag(desc_->inventory->inventory(), *mode, desc_->inventory->items());
      !sorted) {
    core::logWarning("{}", core::formatMessage(messages::BagCommandFailed,
                                               contract::commandName(contract::CommandId::BagSort),
                                               sorted.error().message));
    result(FailedKey, std::nullopt);
    return;
  }
  result(SortedKey, std::nullopt);
}

} // namespace dwe::app
