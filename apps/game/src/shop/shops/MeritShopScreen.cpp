#include "MeritShopScreen.hpp"

#include <CoreLog.hpp>
#include <ScreenSettings.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "MeritShopPresenter.hpp"
#include "ShopListMoves.hpp"

namespace dwe::app {
namespace {

using Phase = MeritShopPhase;

constexpr std::string_view MeritShopRevision = "merit_shop.revision";
// showMapheadSelection(1, 0xfd, 3, ...): show a card, use the points, leave.
constexpr std::int32_t ShowCard = 0;
constexpr std::int32_t UsePoints = 1;
// showMapheadSelection(2 or 3, 0xfd, 2, ...): yes and cancel.
constexpr std::int32_t MeritShopYes = 0;
// The bulk trades option: the most items one trade takes, a bag stack's most.
constexpr std::int32_t MostItemsAtOnce = 99;

// Makes up to `count` trades, stopping at the first that fails; true when one was made.
template <typename Trade>
bool tradeTimes(std::int32_t count, const Trade& trade) {
  std::int32_t made = 0;
  while (made < count && trade()) {
    ++made;
  }
  return made > 0;
}

} // namespace

MeritShopScreen::MeritShopScreen(MeritShopScreenDesc desc)
    : StoryShopScreen({session::StoryScreen::MeritShop}), desc_(desc) {}

void MeritShopScreen::open(const StoryShopKeeper& keeper) {
  if (desc_.shop == nullptr || !desc_.shop->open()) {
    return;
  }
  // openMeritShop reads the keeper from variable 254 (showMapHeadTextbox).
  visit_.keeperSpecies = keeper.species;
  visit_.mapId = keeper.mapId;
  visit_.list = {};
  visit_.choice = 0;
  visit_.card.reset();
  visit_.item.reset();
  visit_.phase = Phase::Greeting;
  desc_.ui->show(MeritShopDocument, true);
  core::logDebug("[port:merit] openMeritShop (shop/script_menu.c:788): keeper '{}' of script id {}",
                 visit_.keeperSpecies, keeper.scriptId);
}

void MeritShopScreen::press(const input::InputState& input) {
  if (visit_.phase != Phase::Closed) {
    visit_.jumpHeld = input.isDown("walk");
  }
  if ((visit_.phase == Phase::CardAmount || visit_.phase == Phase::ItemAmount) &&
      input.wasPressed("extra")) {
    visit_.amount.act("extra");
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
      visit_.choice = MeritShopYes;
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
  case Phase::CardAmount:
  case Phase::ItemAmount:
    actInAmount(action);
    return;
  }
}

void MeritShopScreen::askAmount(std::int32_t most, Phase amount, Phase next) {
  visit_.count = 1;
  if (bulk_ && most > 1) {
    visit_.amount.reset(most);
    visit_.phase = amount;
    return;
  }
  visit_.phase = next;
}

void MeritShopScreen::actInAmount(std::string_view action) {
  const bool cards = visit_.phase == Phase::CardAmount;
  if (action == "cancel") {
    visit_.card.reset();
    visit_.item.reset();
    visit_.phase = cards ? Phase::CardList : Phase::ItemList;
  } else if (action == "confirm") {
    visit_.count = visit_.amount.value;
    visit_.phase = cards ? Phase::CardWorth : Phase::ItemChoice;
  } else {
    visit_.amount.act(action);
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
    if (desc_.shop->talk().choiceCancellable()) {
      answer(count - 1);
    } else {
      desc_.shop->talk().playFailSound();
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
    if (picked == MeritShopYes && visit_.card &&
        tradeTimes(visit_.count, [&] { return desc_.shop->exchange().giveCard(*visit_.card); })) {
      desc_.shop->talk().playTradeSound(visit_.mapId);
    }
    break;
  case Phase::ItemChoice:
    // State 0xc on yes: the item for its price; state 0xd on cancel.
    if (picked == MeritShopYes && visit_.item &&
        tradeTimes(visit_.count, [&] { return desc_.shop->exchange().takeItem(*visit_.item); })) {
      desc_.shop->talk().playTradeSound(visit_.mapId);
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
  if (!moveShopList(visit_.list, action, visit_.jumpHeld, count) && action == "confirm") {
    visit_.phase == Phase::CardList ? pickCard() : pickItem();
  }
}

void MeritShopScreen::pickCard() {
  const auto rows = desc_.shop->exchange().cardRows();
  const auto at = static_cast<std::size_t>(visit_.list.index());
  const std::optional<std::int32_t> worth = at < rows.size() && rows[at]
                                                ? desc_.shop->exchange().cardWorth(rows[at]->card)
                                                : std::nullopt;
  // createMeritCardTradeDialogue: an empty row fails with its sound.
  if (!worth) {
    desc_.shop->talk().playFailSound();
    return;
  }
  visit_.card = rows[at]->card;
  visit_.worth = *worth;
  askAmount(rows[at]->copies, Phase::CardAmount, Phase::CardWorth);
}

void MeritShopScreen::pickItem() {
  const auto offers = desc_.shop->exchange().itemOffers();
  const auto at = static_cast<std::size_t>(visit_.list.index());
  // readSelectedItemMerit: an item the player cannot take fails with its sound.
  if (at >= offers.size() || !offers[at].buyable) {
    desc_.shop->talk().playFailSound();
    return;
  }
  visit_.item = offers[at].item;
  visit_.choice = MeritShopYes;
  const std::int32_t price = offers[at].price;
  askAmount(std::min(price > 0 ? desc_.shop->exchange().merit() / price : MostItemsAtOnce,
                     MostItemsAtOnce),
            Phase::ItemAmount, Phase::ItemChoice);
}

void MeritShopScreen::close() {
  desc_.ui->hide(MeritShopDocument);
  desc_.shop->close();
  visit_.card.reset();
  visit_.item.reset();
  visit_.phase = Phase::Closed;
}

void MeritShopScreen::publish() const {
  screens::publish(
      *desc_.ui,
      meritShopSettings({.shop = *desc_.shop, .session = desc_.session, .species = species()},
                        visit_),
      MeritShopRevision);
}

} // namespace dwe::app
