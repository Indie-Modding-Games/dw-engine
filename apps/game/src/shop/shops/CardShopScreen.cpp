#include "CardShopScreen.hpp"

#include <dwe/core/log.hpp>

#include <algorithm>
#include <cstddef>
#include <utility>

#include "CardShopPresenter.hpp"

namespace dwe::app {
namespace {

using session::CardShopKind;

constexpr std::string_view Revision = "card_shop.revision";
// tickSingleCardShop: left is yes, right is no.
constexpr std::int32_t Yes = 0;
constexpr std::int32_t No = 1;
// tickItemMenuAmountBox: the alternative button moves the amount by ten.
constexpr std::int32_t AmountStep = 10;

} // namespace

bool CardShopScreen::take(const session::StoryScreenRequest& request, const FieldScene& scene) {
  const bool buying = request.screen == session::StoryScreen::CardBuy;
  const bool packs = request.screen == session::StoryScreen::CardPacks;
  if (!buying && !packs && request.screen != session::StoryScreen::CardSell) {
    return false;
  }
  menu_.waiting = request.waits;
  menu_.kind = buying ? CardShopKind::Buy : (packs ? CardShopKind::Pack : CardShopKind::Sell);
  if (desc_.shop == nullptr || !desc_.shop->open(menu_.kind)) {
    return true;
  }
  // openBuyCardMenu and openSellCardMenu read the keeper from variable 254: the map's NPC with
  // that script id, by its species.
  menu_.keeperSpecies.clear();
  for (const auto& npc : scene.map().npcs) {
    if (npc.scriptId == request.first && npc.digimon) {
      menu_.keeperSpecies = *npc.digimon;
    }
  }
  menu_.mapId = scene.map().id;
  menu_.list = {};
  menu_.choice = Yes;
  menu_.picked.reset();
  menu_.summary.clear();
  // The card_shop document draws the boxes: the amount box (script_common.c:
  // renderItemMenuAmountBox, the card, name and price over its two renderHorizontalLine rules) and
  // the "is it OK?" box (renderSingleCardShop: the question, yes and no, the cursor on the choice).
  desc_.ui->show(CardShopDocument, true);
  if (packs) {
    // The bulk purchase: the script has paid one pack; the count starts there.
    menu_.packs.reset(desc_.shop->packLimit());
    menu_.phase = CardShopPhase::Packs;
    core::logDebug("[port:cards] bulk purchase: up to {} packs", menu_.packs.most);
    return true;
  }
  // openBuyCardMenu state 0: without a card left in the stock the keeper says so and the menu does
  // not open (hasAnyCardToBuy).
  if (buying && !game::inventory::hasCardOnSale(desc_.shop->offers())) {
    menu_.phase = CardShopPhase::Talk;
  } else {
    menu_.phase = CardShopPhase::List;
  }
  core::logDebug("[port:cards] {} (shop/script_menu.c): keeper '{}' of script id {}, {}",
                 buying ? "openBuyCardMenu" : "openSellCardMenu", menu_.keeperSpecies,
                 request.first, cardShopPhaseName(menu_.phase));
  return true;
}

void CardShopScreen::press(const input::InputState& input) {
  if (menu_.phase == CardShopPhase::Closed) {
    return;
  }
  menu_.jumpHeld = input.isDown("walk");
  menu_.tenHeld = input.isDown("alt");
  // tickItemMenuAmountBox: square takes the most.
  if (menu_.phase == CardShopPhase::Amount && input.wasPressed("extra") && menu_.picked) {
    menu_.amount = desc_.shop->cards().copies(*menu_.picked);
  }
  if (menu_.phase == CardShopPhase::Packs && input.wasPressed("extra")) {
    menu_.packs.act("extra");
  }
}

void CardShopScreen::act(std::string_view action) {
  switch (menu_.phase) {
  case CardShopPhase::Closed:
    return;
  case CardShopPhase::Talk:
    // openBuyCardMenu state 1 then 2: the keeper's line read, the visit ends.
    if (action == "confirm" || action == "cancel") {
      close();
    }
    return;
  case CardShopPhase::List:
    actInList(action);
    return;
  case CardShopPhase::Confirm:
    actInConfirm(action);
    return;
  case CardShopPhase::Amount:
    actInAmount(action);
    return;
  case CardShopPhase::Packs:
    actInPacks(action);
    return;
  case CardShopPhase::Summary:
    actInSummary(action);
    return;
  }
}

void CardShopScreen::actInPacks(std::string_view action) {
  if (menu_.packs.act(action)) {
    return;
  }
  if (action != "confirm" && action != "cancel") {
    return;
  }
  // Cancel keeps the one pack the script has paid. Each pack is a single purchase: its price, then
  // its draws, in the same order (CardShop::openPacks).
  const std::int32_t count = action == "confirm" ? menu_.packs.value : 1;
  const std::vector<session::PackCard> drawn = desc_.shop->openPacks(count);
  menu_.packsOpened = count;
  menu_.cardsDrawn = static_cast<std::int32_t>(drawn.size());
  menu_.summary = session::summarizePacks(drawn);
  menu_.list = {};
  menu_.phase = CardShopPhase::Summary;
}

void CardShopScreen::actInSummary(std::string_view action) {
  const auto count = static_cast<std::int32_t>(menu_.summary.size());
  if (action == "up") {
    menu_.jumpHeld ? menu_.list.toTop() : menu_.list.up();
  } else if (action == "down") {
    menu_.jumpHeld ? menu_.list.toBottom(count) : menu_.list.down(count);
  } else if (action == "confirm" || action == "cancel") {
    close();
  }
}

void CardShopScreen::actInList(std::string_view action) {
  if (action == "cancel") {
    // tickCardMenu: cancel closes the menu (state 4).
    close();
    return;
  }
  const auto count = static_cast<std::int32_t>(cardShopRows(*desc_.shop, menu_).size());
  if (action == "up") {
    menu_.jumpHeld ? menu_.list.toTop() : menu_.list.up();
  } else if (action == "down") {
    menu_.jumpHeld ? menu_.list.toBottom(count) : menu_.list.down(count);
  } else if (action == "confirm") {
    pick();
  }
}

void CardShopScreen::pick() {
  const std::optional<CardShopRow> row = currentCardShopRow(*desc_.shop, menu_);
  // createSingleCardShopMenu and createItemMenuAmountBox: an empty row, or a card the player cannot
  // buy, fails with its sound.
  if (!row || !row->card || !row->choosable) {
    desc_.shop->playFailSound();
    return;
  }
  menu_.picked = row->card;
  if (menu_.kind == CardShopKind::Buy) {
    menu_.choice = Yes;
    menu_.phase = CardShopPhase::Confirm;
  } else {
    // createItemMenuAmountBox: the box starts at one, up to the copies held.
    menu_.amount = 1;
    menu_.phase = CardShopPhase::Amount;
  }
}

void CardShopScreen::actInConfirm(std::string_view action) {
  if (action == "left" || action == "right") {
    menu_.choice = action == "left" ? Yes : No;
    return;
  }
  if (action == "confirm" && menu_.choice == Yes) {
    // tickSingleCardShop: the card is bought, the slot sold, and the whole menu closes.
    if (desc_.shop->buy(static_cast<std::size_t>(menu_.list.index()))) {
      desc_.shop->playTradeSound(menu_.mapId);
      close();
      return;
    }
    menu_.phase = CardShopPhase::List;
    return;
  }
  if (action == "confirm" || action == "cancel") {
    // No, or cancel: the box closes and the list takes the buttons again.
    menu_.picked.reset();
    menu_.phase = CardShopPhase::List;
  }
}

void CardShopScreen::actInAmount(std::string_view action) {
  if (!menu_.picked) {
    menu_.phase = CardShopPhase::List;
    return;
  }
  const std::int32_t most = desc_.shop->cards().copies(*menu_.picked);
  if (action == "up" && menu_.amount != most) {
    // tickItemMenuAmountBox: ten more stays put past the most.
    const std::int32_t step = menu_.tenHeld ? AmountStep : 1;
    if (menu_.amount + step <= most) {
      menu_.amount += step;
    }
  } else if (action == "down" && menu_.amount != 1) {
    // Ten fewer stays put at none or below.
    const std::int32_t step = menu_.tenHeld ? AmountStep : 1;
    if (menu_.amount - step > 0) {
      menu_.amount -= step;
    }
  } else if (action == "cancel") {
    menu_.picked.reset();
    menu_.phase = CardShopPhase::List;
  } else if (action == "confirm") {
    // The copies go, their price is paid, and the whole menu closes (state 4).
    if (desc_.shop->sell(*menu_.picked, menu_.amount)) {
      desc_.shop->playTradeSound(menu_.mapId);
      close();
      return;
    }
    menu_.picked.reset();
    menu_.phase = CardShopPhase::List;
  }
}

void CardShopScreen::close() {
  desc_.ui->hide(CardShopDocument);
  desc_.shop->close();
  menu_.picked.reset();
  menu_.summary.clear();
  menu_.phase = CardShopPhase::Closed;
}

void CardShopScreen::update(session::StoryScenes& scenes) {
  if (menu_.phase != CardShopPhase::Closed) {
    screens::publish(*desc_.ui, cardShopSettings(*desc_.shop, species_, menu_), Revision);
    return;
  }
  if (menu_.waiting) {
    menu_.waiting = false;
    scenes.screenClosed();
  }
}
