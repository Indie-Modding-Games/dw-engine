#pragma once

#include <FieldQueries.hpp>
#include <dwe/assets/digimon_table.hpp>
#include <dwe/input/input_state.hpp>
#include <dwe/session/game_session.hpp>
#include <dwe/session/merit_shop.hpp>
#include <dwe/session/story_scenes.hpp>
#include <dwe/ui/ui.hpp>

#include <cstdint>
#include <string_view>

#include "MeritShopVisit.hpp"
#include "core/ui/ActionMenuRoutes.hpp"

namespace dwe::app {

inline constexpr std::string_view MeritShopDocument = "merit_shop";

struct MeritShopScreenDesc {
  // They must outlive the screen; without an exchange the story's routine 1 closes at once.
  session::MeritShop* shop = nullptr;
  // The player's name for the choices.
  const session::GameSession* session = nullptr;
  ui::Ui* ui = nullptr;
};

// The merit exchange the story opens (call_routine 1 -> shop/script_menu.c: openMeritShop,
// createCardMenu, tickCardMenu, createMeritCardTradeDialogue; script_common.c: createItemMenu,
// tickItemMenu, readSelectedItemMerit), on the merit_shop document: the keeper greets, the player
// shows a card, uses the merit points or leaves; a card is traded for its worth after a yes, an
// item taken for its price after a yes, and each trade goes back to the three choices. The points
// box shows from the first choice on. The field and the game time wait meanwhile.
class MeritShopScreen
    : public ActionMenuRoutes<MeritShopScreen, contract::CommandId::MeritShopAction> {
public:
  explicit MeritShopScreen(MeritShopScreenDesc desc);

  void setSpecies(const assets::DigimonTable* species) { species_ = species; }
  // Whether a visit is open: the field, the game time and the game's menu wait meanwhile.
  [[nodiscard]] bool active() const { return visit_.phase != MeritShopPhase::Closed; }
  // Takes the story's MeritShop screen, with the keeper the operand (variable 254) names on the
  // map; false for any other screen.
  bool take(const session::StoryScreenRequest& request, const features::field::FieldQueries& field);
  // One merit_shop_action of the document (up, down, confirm, cancel).
  void act(std::string_view action);
  // Once per engine tick: R1 (walk) held makes up and down jump to the ends of a list.
  void press(const input::InputState& input);
  // Once per frame: publishes the visit, and tells the story once it closed.
  void update(session::StoryScenes& scenes);

private:
  void actInChoice(std::string_view action);
  void actInList(std::string_view action);
  void pickCard();
  void pickItem();
  void answer(std::int32_t picked);
  void openList(MeritShopPhase list);
  void close();

  MeritShopScreenDesc desc_;
  const assets::DigimonTable* species_ = nullptr;
  MeritShopVisit visit_;
};

} // namespace dwe::app
