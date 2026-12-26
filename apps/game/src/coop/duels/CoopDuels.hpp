#pragma once

#include <CommandId.hpp>
#include <CoopDuel.hpp>
#include <CoopProtocol.hpp>
#include <InputState.hpp>
#include <RouteTable.hpp>
#include <Ui.hpp>

#include <functional>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "coop/duels/CoopDuelState.hpp"
#include "coop/hud/CoopHud.hpp"
#include "coop/trades/CoopTrades.hpp"
#include "routes/CommandValues.hpp"

namespace dwe::app {

class HostBattles;
class PlaySession;

// The duel document (packages/ui_classic/packs/ui_classic/ui/coop_duel): the small menu opened by
// the action key next to another player («Retar a duelo»), a challenge waiting for its answer, the
// challenge to answer with its countdown, and the host's banner while two guests duel.
inline constexpr std::string_view CoopDuelDocument = "coop_duel";
inline constexpr std::string_view CoopDuelRevisionSetting = "coop_duel.revision";

// The friendly duels of a played co-op game (#458; docs/architecture/coop-combat.md, "Friendly
// duels"). On the host it runs the broker (game::coop::DuelBroker) for the whole session, starts
// each accepted duel's battle through HostBattles and tells the broker how it ended; on a guest
// only the guest's side. A player's own game judges whether that player can duel now: the
// challenger before asking, the challenged one before answering (it declines with the reason).
class CoopDuels {
public:
  static constexpr std::string_view Name = "coop_duels";
  using Role = CoopDuelRole;
  using LabelOf = std::function<CoopPeerLabel(game::coop::PlayerId)>;
  using Notice = CoopDuelNotice;

  CoopDuels(ui::Ui& ui, HostBattles& battles) {
    state_.ui = &ui;
    state_.battles = &battles;
  }

  // Once per tick after the battles' tick. `links` as for the trades. On the host `world` lists
  // every player of the session (where it stands, what keeps it from a duel).
  void tick(PlaySession& play, std::span<const CoopBridgePeer> links, Role role,
            game::coop::PlayerId self, std::span<const game::coop::DuelPlace> world,
            const LabelOf& labelOf);
  // The document's commands while this player has a side in the duels (each is taken, and does
  // nothing, before it has one): the menu's challenge, the answer to a challenge (true accepts),
  // and calling the menu or this player's challenge off.
  static constexpr auto routes() {
    using contract::CommandId;
    constexpr auto Dueling = routing::when<&CoopDuels::dueling>;
    return routing::commands(
        routing::on<CommandId::CoopDuelChallenge>(&CoopDuels::challenge, Dueling),
        routing::on<CommandId::CoopDuelAnswer>(&CoopDuels::answer, Dueling, routing::as<FlagValue>),
        routing::on<CommandId::CoopDuelCancel>(&CoopDuels::cancel, Dueling));
  }
  [[nodiscard]] bool dueling() const;
  void challenge();
  void answer(bool yes);
  void cancel();
  // The action key in the field: next to another player the next tick opens the menu.
  void press(const input::InputState& input, const PlaySession& play);
  // The host: a player left the session (its duel closes; a fighting one is its loss).
  void playerLeft(PlaySession* play, game::coop::PlayerId player);
  // The guest: the host went.
  void hostLeft();
  void reset();
  [[nodiscard]] std::optional<Notice> takeNotice();
  [[nodiscard]] const std::optional<game::coop::DuelParty>& party() const;

  // What keeps this player's own game from a duel now.
  [[nodiscard]] game::coop::DuelBlock localBlock(const PlaySession& play) const;
  // Whether this player's partner fights apart: its species is not the same in every game.
  void setApart(bool apart) { state_.apart = apart; }

private:
  CoopDuelState state_;
};

} // namespace dwe::app
