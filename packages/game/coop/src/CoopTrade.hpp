#pragma once

#include <CoopProtocol.hpp>
#include <CoopTradeParty.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace dwe::game::coop {

// Item trades between two players of the session (#360; apps/docs/architecture/multiplayer.md,
// "Item trades"). The host's TradeBroker referees every trade; each player's TradeParty (the host's
// own too) keeps its side and checks and swaps the items on its own bag through a TradeBag. A bag
// is only ever written by its owner's game: the broker asks, it never moves items itself.
//
// A trade goes: ask (to a player on the same map, free of other trades and battles) → answer →
// both put items on the table (each change clears both confirmations) → both confirm the same
// revision → the broker freezes the table and asks each side to check the swap (prepare) → when
// both can, it tells both to apply it (commit) → when both applied it, done. A side that cannot
// check or apply it, a side that leaves, or a cancel before the freeze closes the trade with both
// bags as they were: a side that had applied it is told to undo it (revert).

// What the broker knows of a player of the session: the map it stands on (empty between maps) and
// whether it is busy (a battle).
struct TradePlace {
  PlayerId player = HostPlayerId;
  std::string map;
  bool busy = false;
};
using TradeWorld = std::span<const TradePlace>;

// A message for one player (the host's own party gets its own from the app, not the link).
struct TradeMail {
  PlayerId to = HostPlayerId;
  Message message;

  friend bool operator==(const TradeMail&, const TradeMail&) = default;
};

// Whether an offer is one the table takes: at most MaxTradeItems lines, each item once, 1 to
// MaxTradeCount of each.
[[nodiscard]] bool validOffer(std::span<const TradeItem> items);

// The host's referee. It holds no bag: it numbers the trades, keeps each table and judges every
// message by who sent it and the trade's phase. A player is in one trade at a time.
class TradeBroker {
public:
  // A trade message from player `from` (the host's own party's too), with the session's players
  // as they are now. What to send, and to whom.
  [[nodiscard]] std::vector<TradeMail> receive(PlayerId from, const Message& message,
                                               TradeWorld world);
  // Once per tick: trades not yet frozen whose players left, went apart or got busy close; a
  // frozen one whose player left closes too, the other side undoing what it applied.
  [[nodiscard]] std::vector<TradeMail> tick(TradeWorld world);
  // A player left the session (a Leave, a dropped link): its trade closes now.
  [[nodiscard]] std::vector<TradeMail> leave(PlayerId player);

  // The trade player `player` is in, as the table shows it.
  [[nodiscard]] std::optional<TradeState> tradeOf(PlayerId player) const;
  // How a past trade closed (the last few are kept, so a late or repeated message for it does
  // nothing); none for one open or unknown.
  [[nodiscard]] std::optional<TradeClosed> closed(std::uint32_t trade) const;
  [[nodiscard]] std::size_t open() const { return deals_.size(); }

private:
  struct Deal {
    TradeState state;
    // The sides' answers to the prepare and the commit, by side.
    std::array<std::optional<TradeCheck>, 2> prepared;
    std::array<std::optional<TradeCheck>, 2> applied;
    bool committed = false;
  };

  [[nodiscard]] Deal* dealOf(PlayerId player);
  [[nodiscard]] Deal* dealOf(std::uint32_t trade, PlayerId from, std::size_t& side);
  void ask(PlayerId from, const TradeAsk& ask, TradeWorld world, std::vector<TradeMail>& out);
  void answer(Deal& deal, std::size_t side, const TradeAnswer& answer, std::vector<TradeMail>& out);
  void offer(Deal& deal, std::size_t side, const TradeOffer& offer, std::vector<TradeMail>& out);
  void confirm(Deal& deal, std::size_t side, const TradeConfirm& confirm,
               std::vector<TradeMail>& out);
  void reply(Deal& deal, std::size_t side, const TradeReply& reply, std::vector<TradeMail>& out);
  void broadcast(const Deal& deal, std::vector<TradeMail>& out) const;
  // Closes the deal: the commit's undo to every side still there that may have applied it, then
  // the close to both. `gone` is a side that left (it gets nothing).
  void close(std::uint32_t trade, TradeOutcome outcome, PlayerId by, std::vector<TradeMail>& out,
             std::optional<PlayerId> gone = std::nullopt);
  void remember(const TradeClosed& closed);

  std::uint32_t next_ = 1;
  std::map<std::uint32_t, Deal> deals_;
  std::deque<TradeClosed> history_;
};

} // namespace dwe::game::coop
