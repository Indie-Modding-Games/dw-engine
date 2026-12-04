#pragma once

#include <FieldQueries.hpp>
#include <dwe/assets/digimon_table.hpp>
#include <dwe/game/story/story_ports.hpp>
#include <dwe/input/input_state.hpp>
#include <dwe/session/game_session.hpp>
#include <dwe/session/item_trader.hpp>
#include <dwe/session/story_scenes.hpp>
#include <dwe/ui/ui.hpp>

#include <string_view>

#include "TradeVisit.hpp"
#include "core/ui/ActionMenuRoutes.hpp"
#include "shop/shops/StoryShopScreen.hpp"

namespace dwe::app {

inline constexpr std::string_view TradeMenuDocument = "trade_menu";

struct TradeScreenDesc {
  // They must outlive the screen; without a trader the story's routine 2 closes at once.
  session::ItemTrader* trader = nullptr;
  // The player's name for the yes-or-no; the refusal's sound.
  const session::GameSession* session = nullptr;
  game::story::SoundPort* sound = nullptr;
  ui::Ui* ui = nullptr;
};

// The item trader the story opens (call_routine 2 -> shop/script_menu.c: openMojyamonShop,
// createMojyaTradeMenu, tickMojyaTradeMenu, updateMojyaTradeStrings), on the trade_menu document:
// the trader greets and asks, the player picks a row of the table (what the bag gives, what the
// trader gives), the trader asks again and the player says yes or no; the trade or the farewell
// closes the visit. The field and the game time wait meanwhile. With the bulk trades on (an engine
// improvement), an item the bag could trade more than once first asks "How many?"; the yes then
// makes that many single trades.
class TradeScreen : public StoryShopScreen,
                    public ActionMenuRoutes<TradeScreen, contract::CommandId::TradeAction> {
public:
  explicit TradeScreen(TradeScreenDesc desc);

  // The bulk_trades option (on by default).
  void setBulk(bool enabled) { bulk_ = enabled; }
  // Whether a visit is open: the field, the game time and the game's menu wait meanwhile.
  [[nodiscard]] bool active() const override { return visit_.phase != TradePhase::Closed; }
  // One trade_action of the document (up, down, confirm, cancel and the amount's buttons).
  void act(std::string_view action);
  // Once per engine tick: R1 (walk) held makes up and down jump to the ends.
  void press(const input::InputState& input) override;

private:
  void actInList(std::string_view action);
  void actInAmount(std::string_view action);
  void refuse();
  void close();
  // The story's TradeShop screen, with the trader the keeper names.
  void open(const StoryShopKeeper& keeper) override;
  void publish() const override;

  TradeScreenDesc desc_;
  bool bulk_ = true;
  TradeVisit visit_;
};

} // namespace dwe::app
