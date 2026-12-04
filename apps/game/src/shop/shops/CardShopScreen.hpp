#pragma once

#include <FieldQueries.hpp>
#include <dwe/assets/digimon_table.hpp>
#include <dwe/input/input_state.hpp>
#include <dwe/session/card_shop.hpp>
#include <dwe/session/story_scenes.hpp>
#include <dwe/ui/ui.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "CardShopMenu.hpp"
#include "core/ui/ActionMenuRoutes.hpp"

namespace dwe::app {

inline constexpr std::string_view CardShopDocument = "card_shop";

struct CardShopScreenDesc {
  // They must outlive the screen; without a shop the story's card menus close at once.
  session::CardShop* shop = nullptr;
  ui::Ui* ui = nullptr;
};

// The card shop's menus the story opens (call_routine 14 with trigger 4 or 3 -> shop/script_menu.c:
// openBuyCardMenu, openSellCardMenu, createCardMenu, tickCardMenu), on the card_shop document: the
// day's stock with its prices and the "is it OK?" box (createSingleCardShopMenu,
// tickSingleCardShop), or the cards held with what the shop pays and the amount box
// (createItemMenuAmountBox, tickItemMenuAmountBox). The keeper talks over the list. A trade closes
// the menu; the field and the game time wait meanwhile. With the bulk trades on (an engine
// improvement), routine 14's pack opens here instead: "How many packs?" in the amount box, then the
// cards they gave, grouped, on the list.
class CardShopScreen
    : public ActionMenuRoutes<CardShopScreen, contract::CommandId::CardShopAction> {
public:
  explicit CardShopScreen(CardShopScreenDesc desc) : desc_(desc) {}

  void setSpecies(const assets::DigimonTable* species) { species_ = species; }
  // Whether a menu is open: the field, the game time and the game's menu wait meanwhile.
  [[nodiscard]] bool active() const { return menu_.phase != CardShopPhase::Closed; }
  // Takes the story's CardBuy, CardSell and CardPacks screens; false for any other screen.
  bool take(const session::StoryScreenRequest& request, const features::field::FieldQueries& field);
  // The document's button (card_shop_action) while a menu is open.
  void act(std::string_view action);
  // Once per engine tick: R1 (walk) held makes up and down jump to the ends; in the amount box the
  // alternative button (alt) held moves by ten and square (extra) takes the most.
  void press(const input::InputState& input);
  // Once per frame: publishes the menu, and tells the story once it closed.
  void update(session::StoryScenes& scenes);

private:
  void actInList(std::string_view action);
  void actInConfirm(std::string_view action);
  void actInAmount(std::string_view action);
  void actInPacks(std::string_view action);
  void actInSummary(std::string_view action);
  void pick();
  void close();

  CardShopScreenDesc desc_;
  const assets::DigimonTable* species_ = nullptr;
  CardShopMenu menu_;
};

} // namespace dwe::app
