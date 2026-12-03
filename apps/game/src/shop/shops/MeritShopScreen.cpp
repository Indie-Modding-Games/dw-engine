#include "MeritShopScreen.hpp"

#include <dwe/core/log.hpp>
#include <dwe/screens/screen_settings.hpp>

#include <cstddef>
#include <optional>

#include "MeritShopPresenter.hpp"

namespace dwe::app {
namespace {

using Phase = MeritShopPhase;

constexpr std::string_view Revision = "merit_shop.revision";
// showMapheadSelection(1, 0xfd, 3, ...): show a card, use the points, leave.
constexpr std::int32_t ShowCard = 0;
constexpr std::int32_t UsePoints = 1;
// showMapheadSelection(2 or 3, 0xfd, 2, ...): yes and cancel.
constexpr std::int32_t Yes = 0;

} // namespace

MeritShopScreen::MeritShopScreen(MeritShopScreenDesc desc) : desc_(desc) {}

bool MeritShopScreen::take(const session::StoryScreenRequest& request, const FieldScene& scene) {
  if (request.screen != session::StoryScreen::MeritShop) {
    return false;
  }
  visit_.waiting = request.waits;
  if (desc_.shop == nullptr || !desc_.shop->open()) {
    return true;
  }
  // openMeritShop reads the keeper from variable 254 (showMapHeadTextbox): the map's NPC with that
  // script id, by its species.
  visit_.keeperSpecies.clear();
  for (const auto& npc : scene.map().npcs) {
    if (npc.scriptId == request.first && npc.digimon) {
      visit_.keeperSpecies = *npc.digimon;
    }
  }
  visit_.mapId = scene.map().id;
  visit_.list = {};
  visit_.choice = 0;
  visit_.card.reset();
  visit_.item.reset();
  visit_.phase = Phase::Greeting;
  desc_.ui->show(MeritShopDocument, true);
  core::logDebug("[port:merit] openMeritShop (shop/script_menu.c:788): keeper '{}' of script id {}",
                 visit_.keeperSpecies, request.first);
  return true;
}

void MeritShopScreen::press(const input::InputState& input) {
  if (visit_.phase != Phase::Closed) {
    visit_.jumpHeld = input.isDown("walk");
  }
}

void MeritShopScreen::act(std::string_view action) {
  switch (visit_.phase) {
  case Phase::Closed:
    return;
  case Phase::Greeting:
    // State 1 (tickConfirmDialogue): only confirm goes on, to state 3.
    if (action == "confirm") {
      visit_.choice = 0;
      visit_.phase = Phase::Choice;
    }
    return;
  case Phase::CardWorth:
    // The worth read, state 7 asks to give it.
    if (action == "confirm") {
      visit_.choice = Yes;
      visit_.phase = Phase::CardChoice;
    }
    return;
  case Phase::Choice:
  case Phase::CardChoice:
  case Phase::ItemChoice:
    actInChoice(action);
    return;
  case Phase::CardList:
  case Phase::ItemList:
    actInList(action);
    return;
  }
}

void MeritShopScreen::actInChoice(std::string_view action) {
  const std::int32_t count = meritShopChoiceCount(visit_.phase);
  if (action == "up" || action == "down") {
    // tickSelectionDialogue: the cursor wraps around.
    visit_.choice = (visit_.choice + (action == "up" ? count - 1 : 1)) % count;
  } else if (action == "confirm") {
    answer(visit_.choice);
  } else if (action == "cancel") {
    // Cancel answers the last choice, unless trigger 0x31 is set.
    if (desc_.shop->choiceCancellable()) {
      answer(count - 1);
    } else {
      desc_.shop->playFailSound();
    }
  }
}

void MeritShopScreen::answer(std::int32_t picked) {
  switch (visit_.phase) {
  case Phase::Choice:
    if (picked == ShowCard) {
      openList(Phase::CardList);
    } else if (picked == UsePoints) {
      openList(Phase::ItemList);
    } else {
      // State 6: the points box closes and so does the visit.
      close();
    }
    return;
  case Phase::CardChoice:
    // State 8 on yes: the card goes for its worth; state 9 on cancel. Both close the list and go
    // back to the three choices.
    if (picked == Yes && visit_.card && desc_.shop->giveCard(*visit_.card)) {
      desc_.shop->playTradeSound(visit_.mapId);
    }
    break;
  case Phase::ItemChoice:
    // State 0xc on yes: the item for its price; state 0xd on cancel.
    if (picked == Yes && visit_.item && desc_.shop->takeItem(*visit_.item)) {
      desc_.shop->playTradeSound(visit_.mapId);
    }
    break;
  default:
    return;
  }
  visit_.card.reset();
  visit_.item.reset();
  visit_.choice = 0;
  visit_.phase = Phase::Choice;
}

void MeritShopScreen::openList(Phase list) {
  // createCardMenu and createItemMenu: a new list starts at its first row.
  visit_.list = {};
  visit_.phase = list;
}

void MeritShopScreen::actInList(std::string_view action) {
  if (action == "cancel") {
    // tickCardMenu and tickItemMenu: state 0xa closes the list, back to the three choices.
    visit_.choice = 0;
    visit_.phase = Phase::Choice;
    return;
  }
  const std::int32_t count = meritShopRowCount(*desc_.shop, visit_);
  if (action == "up") {
    visit_.jumpHeld ? visit_.list.toTop() : visit_.list.up();
  } else if (action == "down") {
    visit_.jumpHeld ? visit_.list.toBottom(count) : visit_.list.down(count);
  } else if (action == "confirm") {
    visit_.phase == Phase::CardList ? pickCard() : pickItem();
  }
}

void MeritShopScreen::pickCard() {
  const auto rows = desc_.shop->cardRows();
  const auto at = static_cast<std::size_t>(visit_.list.index());
  const std::optional<std::int32_t> worth =
      at < rows.size() && rows[at] ? desc_.shop->cardWorth(rows[at]->card) : std::nullopt;
  // createMeritCardTradeDialogue: an empty row fails with its sound.
  if (!worth) {
    desc_.shop->playFailSound();
    return;
  }
  visit_.card = rows[at]->card;
  visit_.worth = *worth;
  visit_.phase = Phase::CardWorth;
}

void MeritShopScreen::pickItem() {
  const auto offers = desc_.shop->itemOffers();
  const auto at = static_cast<std::size_t>(visit_.list.index());
  // readSelectedItemMerit: an item the player cannot take fails with its sound.
  if (at >= offers.size() || !offers[at].buyable) {
    desc_.shop->playFailSound();
    return;
  }
  visit_.item = offers[at].item;
  visit_.choice = Yes;
  visit_.phase = Phase::ItemChoice;
}

void MeritShopScreen::close() {
  desc_.ui->hide(MeritShopDocument);
  desc_.shop->close();
  visit_.card.reset();
  visit_.item.reset();
  visit_.phase = Phase::Closed;
}

void MeritShopScreen::update(session::StoryScenes& scenes) {
  if (visit_.phase != Phase::Closed) {
    screens::publish(
        *desc_.ui,
        meritShopSettings({.shop = *desc_.shop, .session = desc_.session, .species = species_},
                          visit_),
        Revision);
    return;
  }
  if (visit_.waiting) {
    visit_.waiting = false;
    scenes.screenClosed();
  }
}

} // namespace dwe::app
