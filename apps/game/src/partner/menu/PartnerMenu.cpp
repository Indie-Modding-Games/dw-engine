#include "partner/menu/PartnerMenu.hpp"

#include <BagView.hpp>
#include <CardsAdapter.hpp>
#include <CityAdapter.hpp>
#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <Inventory.hpp>
#include <InventoryUse.hpp>
#include <NameKeys.hpp>
#include <Partner.hpp>
#include <PartnerStatusView.hpp>
#include <PlayerPerksView.hpp>
#include <PlayerToolsAdapter.hpp>
#include <PlayerToolsView.hpp>
#include <PoopCareAdapter.hpp>
#include <ScreenSettings.hpp>
#include <StoryAdapter.hpp>

#include <charconv>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "core/ui/Messages.hpp"
#include "partner/menu/PartnerBag.hpp"
#include "player_city.hpp"

namespace dwe::app {
namespace {

// The pause menu, which the partner menu replaces when it opens from it.
constexpr std::string_view PauseMenuDocument = "pause_menu";
// The gauge of the poop kit's slot: the bag's fill (rules/original/player_tools.yaml).
constexpr std::string_view PoopBagGauge = "poop_bag";
// The player page's card list: 11 by 6 slots (game_menu.c: renderCardsView).
constexpr std::int32_t PlayerCardSlots = 66;

// The values of 0 to count - 1, as "0,2,1" (the player page's lists).
std::string numberList(std::int32_t count, const std::function<std::int32_t(std::int32_t)>& value) {
  std::string list;
  for (std::int32_t i = 0; i < count; ++i) {
    if (i > 0)
      list += ',';
    list += std::to_string(value(i));
  }
  return list;
}

constexpr std::string_view PraisedKey = "partner_menu.care_result.praised";
constexpr std::string_view ScoldedKey = "partner_menu.care_result.scolded";

} // namespace

core::Result<void> PartnerMenu::giveItem(std::string_view argument) {
  const std::size_t separator = argument.find(BagMoveSeparator);
  if (separator == std::string_view::npos) {
    return core::fail(core::formatMessage(messages::BadGiveItem, argument));
  }
  const std::string_view id = argument.substr(0, separator);
  const std::optional<std::size_t> count = parseBagNumber(argument.substr(separator + 1));
  if (!count || *count == 0) {
    return core::fail(core::formatMessage(messages::BadGiveItem, argument));
  }
  const std::optional<assets::ItemHandle> item = desc_.inventory->items().handleOf(id);
  if (!item) {
    return core::fail(core::formatMessage(messages::UnknownItem, id));
  }
  const game::inventory::AddResult added =
      desc_.inventory->inventory().add(*item, static_cast<std::int32_t>(*count));
  core::logInfo("{}", core::formatMessage(messages::GaveItem, id, *count, added.added));
  bag().publish();
  return {};
}

core::Result<void> PartnerMenu::useItem(std::string_view id) {
  const std::optional<assets::ItemHandle> item = desc_.inventory->items().handleOf(id);
  if (!item) {
    return core::fail(core::formatMessage(messages::UnknownItem, id));
  }
  auto used = desc_.inventory->parts().partnerUse.use(*desc_.session, *item);
  if (!used) {
    return std::unexpected{used.error()};
  }
  const std::string_view outcome = bagResultKeyOf(used->outcome);
  core::logInfo("{}", core::formatMessage(messages::UsedItem, id, outcome));
  bag().result(outcome, item);
  return {};
}

void PartnerMenu::update() {
  const bool pauseMenuOpened = !state_.pauseMenuOpen;
  state_.pauseMenuOpen = desc_.ui->isVisible(PauseMenuDocument) && desc_.session->playing();
  if (state_.pauseMenuOpen) {
    publishPlayer(pauseMenuOpened);
  }
  if (desc_.ui->isVisible(PartnerMenuDocument)) {
    bag().publish();
  }
}

void PartnerMenu::publishPlayer(bool withCity) const {
  if (!desc_.session->playing()) {
    return;
  }
  desc_.ui->setSetting("player.name", desc_.session->progress().names().tamer);
  desc_.ui->setSetting("player.level",
                       static_cast<double>(desc_.session->progress().tamer().level));
  desc_.ui->setSetting("player.bits", static_cast<double>(desc_.inventory->inventory().money()));
  const auto minutes = static_cast<std::int64_t>(desc_.session->progress().playSeconds()) / 60;
  desc_.ui->setSetting("player.seconds", static_cast<double>(minutes * 60));
  // game_menu.c: renderPlayerInfoView shows the player's raised count and the medals held.
  desc_.ui->setSetting("player.raised",
                       static_cast<double>(desc_.session->progress().tamer().raised));
  if (desc_.cards != nullptr) {
    // renderCardsView and renderCardCount: the copies of each card, a held one with its icon.
    desc_.ui->setSetting("player.cards.copies", numberList(PlayerCardSlots, [&](std::int32_t card) {
                           return desc_.cards->copies(card);
                         }));
  }
  if (desc_.story != nullptr) {
    const session::StoryAdapter& story = *desc_.story;
    desc_.ui->setSetting("player.medals", static_cast<double>(story.record().medalCount()));
    // renderMedalView: a held medal shows uncovered, with its name and lines.
    desc_.ui->setSetting("player.medals.held",
                         numberList(session::ChartedMedalCount, [&](std::int32_t medal) {
                           return story.record().hasMedal(medal) ? 1 : 0;
                         }));
    // renderPlayerInfoView: the item boxes' icons.
    desc_.ui->setSetting("player.items.held",
                         numberList(session::PlayerItemCount, [&](std::int32_t slot) {
                           return story.record().hasPlayerItem(slot) ? 1 : 0;
                         }));
    publishTools();
    std::string raised;
    for (const auto index : desc_.story->record().raisedSpecies()) {
      if (!raised.empty())
        raised += ',';
      raised += std::to_string(index);
    }
    desc_.ui->setSetting("player.chart.raised", std::move(raised));
  }
  const std::string& species = desc_.session->partner().state().species;
  const assets::DigimonRow* row = desc_.species != nullptr ? desc_.species->find(species) : nullptr;
  desc_.ui->setSetting("player.chart.partner",
                       static_cast<double>(row != nullptr ? row->index : -1));
  desc_.ui->setSetting("player.chart.partner_name", row != nullptr ? row->name : species);
  if (desc_.city != nullptr && withCity) {
    publishCityTab(*desc_.ui, cityTab(desc_.city->residents()), desc_.city->prosperity());
  }
  if (withCity) {
    for (const screens::ScreenSetting& setting :
         screens::perkSettings(desc_.session->rules().sessionRules().perks)) {
      desc_.ui->setSetting(setting.name, setting.value);
    }
  }
}

void PartnerMenu::publishTools() const {
  if (desc_.tools == nullptr || desc_.inventory == nullptr) {
    return;
  }
  const std::vector<game::inventory::ToolSlot> slots = desc_.tools->slots();
  const session::PoopCareAdapter* care = desc_.care;
  const auto gaugeOf = [care](std::string_view gauge) -> std::optional<screens::ToolGauge> {
    if (gauge != PoopBagGauge || care == nullptr || !care->active()) {
      return std::nullopt;
    }
    return screens::ToolGauge{.filled = care->record().bag, .capacity = care->cleanup().capacity()};
  };
  for (const screens::ScreenSetting& setting :
       screens::playerToolSettings(slots, desc_.inventory->items(), gaugeOf)) {
    desc_.ui->setSetting(setting.name, setting.value);
  }
}

void PartnerMenu::open(const ui::UiValue& page) {
  const auto* name = std::get_if<std::string>(&page);
  std::string_view start = name != nullptr ? std::string_view{*name} : std::string_view{};
  const bool shortcut = start.starts_with(PartnerMenuShortcutPrefix);
  if (shortcut) {
    start.remove_prefix(PartnerMenuShortcutPrefix.size());
  }
  std::string_view filter;
  if (const std::size_t colon = start.find(':'); shortcut && colon != std::string_view::npos) {
    filter = start.substr(colon + 1);
    start = start.substr(0, colon);
  }
  const std::string_view startPage =
      start == PartnerMenuItemsPage ? PartnerMenuItemsPage : PartnerMenuStatusPage;
  desc_.ui->setSetting(PartnerMenuStartPageSetting, std::string{startPage});
  show();
  if (shortcut) {
    desc_.ui->setSetting(PartnerMenuContextSetting, std::string{PartnerMenuShortcutContext});
    desc_.ui->setSetting(PartnerMenuFilterSetting,
                         std::string{startPage == PartnerMenuItemsPage ? filter : ""});
  }
}

void PartnerMenu::toggleTechnique(const ui::UiValue& slot) {
  const auto* number = std::get_if<double>(&slot);
  if (number == nullptr || desc_.battle == nullptr || !desc_.session->playing() || *number < 0 ||
      *number >= 16 || *number != static_cast<double>(static_cast<int>(*number))) {
    return;
  }
  const auto result = desc_.battle->moveBook().toggleTechnique(
      *desc_.session, static_cast<session::MoveSlot>(*number));
  desc_.ui->setSetting("partner.technique.result",
                       std::string{result == session::TechniqueToggle::Full
                                       ? "partner_menu.tech.full"
                                   : result == session::TechniqueToggle::Unavailable
                                       ? "partner_menu.tech.unavailable"
                                       : ""});
  bag().publish();
}

void PartnerMenu::use(const ui::UiValue& slot) {
  if (const auto* number = std::get_if<double>(&slot)) {
    bag().use(*number);
  }
}

void PartnerMenu::move(const ui::UiValue& slots) {
  if (const auto* text = std::get_if<std::string>(&slots)) {
    bag().move(*text);
  }
}

void PartnerMenu::drop(const ui::UiValue& slot) {
  if (const auto* number = std::get_if<double>(&slot)) {
    bag().drop(*number);
  }
}

void PartnerMenu::sort(const ui::UiValue& mode) {
  if (const auto* number = std::get_if<double>(&mode)) {
    bag().sort(*number);
  }
}

void PartnerMenu::press(const input::InputState& input) {
  if (input.wasPressed("extra") && desc_.ui->isVisible(PartnerMenuDocument)) {
    state_.extraPresses += 1.0;
    desc_.ui->setSetting(ExtraPressesSetting, state_.extraPresses);
  }
}

void PartnerMenu::show() {
  desc_.ui->hide(PauseMenuDocument);
  desc_.ui->setSetting(PartnerMenuContextSetting, std::string{});
  desc_.ui->setSetting(PartnerMenuFilterSetting, std::string{});
  desc_.ui->setSetting(screens::BagResultSetting, std::string{});
  desc_.ui->setSetting(BagResultItemSetting, std::string{});
  desc_.ui->setSetting(CareResultSetting, std::string{});
  bag().publish();
  desc_.ui->show(PartnerMenuDocument, true);
}

void PartnerMenu::care(bool scold) {
  if (!desc_.session->playing() || !desc_.session->partner().mood().takesPraise()) {
    return;
  }
  if (scold) {
    desc_.session->care().scold();
  } else {
    desc_.session->care().praise();
  }
  desc_.ui->setSetting(CareResultSetting, std::string{scold ? ScoldedKey : PraisedKey});
  bag().publish();
}

screens::ScreenSettings PartnerMenu::statusSettings() const {
  return partnerStatusOf(desc_);
}

PartnerBag PartnerMenu::bag() const {
  return PartnerBag{desc_, state_.bagContext};
}

} // namespace dwe::app
