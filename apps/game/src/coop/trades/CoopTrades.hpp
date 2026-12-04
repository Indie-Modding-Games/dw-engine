#pragma once

#include <CommandId.hpp>
#include <RouteTable.hpp>
#include <dwe/game/coop/protocol.hpp>
#include <dwe/game/coop/trade.hpp>
#include <dwe/game/inventory/inventory.hpp>
#include <dwe/input/input_state.hpp>
#include <dwe/ui/ui.hpp>

#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "coop/hud/CoopHud.hpp"
#include "coop/trades/CoopTradeState.hpp"
#include "routes/CommandValues.hpp"

namespace dwe::app {

class CoopGameplayBridge;
class PlaySession;

// The trade document (packages/content/packs/game/ui/coop_trade): an ask waiting for its answer, an
// ask to answer, and the table with this player's bag, both offers and both confirmations.
inline constexpr std::string_view CoopTradeDocument = "coop_trade";
// The action that asks the nearest player in reach for a trade (T, the pad's right stick press).
inline constexpr std::string_view CoopTradeAction = "trade";
// Each publish counts it up (packages/content/packs/ui/contract.yaml lists every setting).
inline constexpr std::string_view CoopTradeRevisionSetting = "coop_trade.revision";
// How near another player must stand to be asked, in world units (five collision cells).
inline constexpr float CoopTradeReach = 500.0F;

// One link of this game as the trades use it: the player at its other end and its bridge.
struct CoopTradeLink {
  game::coop::PlayerId player = game::coop::HostPlayerId;
  CoopGameplayBridge* bridge = nullptr;
};

// Sends `message` over the link to `to`; a missing link or a failed send is logged with `what`
// naming the message's kind.
void sendOverLink(std::span<const CoopTradeLink> links, game::coop::PlayerId to,
                  const game::coop::Message& message, std::string_view what);

// The item trades of a played co-op game (#360; apps/docs/architecture/multiplayer.md, "Item
// trades"). On the host it runs the broker (game::coop::TradeBroker) for the whole session and the
// host's own side of its trades; on a guest only the guest's side, whose messages go to the host.
// Either way each player's bag is changed by its own game only.
class CoopTrades {
public:
  static constexpr std::string_view Name = "coop_trades";
  using Role = CoopTradeRole;
  // How a player is named in the document and the notices.
  using LabelOf = std::function<CoopPeerLabel(game::coop::PlayerId)>;
  using Notice = CoopTradeNotice;

  explicit CoopTrades(ui::Ui& ui) { state_.ui = &ui; }

  // Once per tick after the game's tick. `self` is this player's id. `links` are the host's, one
  // per guest (the broker's mail to a guest goes through its own, so any two players trade), or a
  // guest's one to the host; none while there is no link. On the host `world` lists every player
  // of the session (where it stands, whether it is busy).
  void tick(PlaySession& play, std::span<const CoopTradeLink> links, Role role,
            game::coop::PlayerId self, std::span<const game::coop::TradePlace> world,
            const LabelOf& labelOf);
  // The document's commands while this player has a side in the trades (each is taken, and does
  // nothing, before it has one): the answer to an ask (true accepts), one more of a bag's item on
  // the table and one less (its id), the confirmation (true) or taking it back, and calling it off.
  static constexpr auto routes() {
    using contract::CommandId;
    using routing::as;
    using routing::when;
    constexpr auto Trading = when<&CoopTrades::trading>;
    return routing::commands(
        routing::on<CommandId::CoopTradeAnswer>(&CoopTrades::answer, Trading, as<FlagValue>),
        routing::on<CommandId::CoopTradeAdd>(&CoopTrades::add, Trading, as<TextValue>),
        routing::on<CommandId::CoopTradeTake>(&CoopTrades::takeBack, Trading, as<TextValue>),
        routing::on<CommandId::CoopTradeConfirm>(&CoopTrades::confirm, Trading, as<FlagValue>),
        routing::on<CommandId::CoopTradeCancel>(&CoopTrades::cancel, Trading));
  }
  [[nodiscard]] bool trading() const;
  void answer(bool yes);
  void add(const std::string& item);
  void takeBack(const std::string& item);
  void confirm(bool yes);
  void cancel();
  // The trade action in the field: the nearest player in reach is asked on the frame's
  // askNearest.
  void press(const input::InputState& input, const PlaySession& play);
  // Once per frame where the players are drawn: asks the nearest player in reach if the action
  // was pressed, and says whether `tagged` can be asked now (the hint under its tag).
  bool askNearest(const PlaySession& play, game::coop::PlayerId tagged);
  // The host: a player left the session (its trade closes, the other side undoing a swap).
  void playerLeft(game::coop::PlayerId player);
  // The guest: the host went.
  void hostLeft();
  // No game is played any more.
  void reset();
  [[nodiscard]] std::optional<Notice> takeNotice();
  // The player's side, for tests and the report.
  [[nodiscard]] const std::optional<game::coop::TradeParty>& party() const;

private:
  CoopTradeState state_;
};

} // namespace dwe::app
