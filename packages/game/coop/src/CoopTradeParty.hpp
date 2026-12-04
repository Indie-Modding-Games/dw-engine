#pragma once

#include <CoopPendingAsk.hpp>
#include <CoopProtocol.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace dwe::game::coop {

// A player's bag as a trade sees it (the app's inventory). `give` and `get` are ids and counts.
class TradeBag {
public:
  TradeBag() = default;
  virtual ~TradeBag() = default;
  TradeBag(const TradeBag&) = delete;
  TradeBag& operator=(const TradeBag&) = delete;
  TradeBag(TradeBag&&) = delete;
  TradeBag& operator=(TradeBag&&) = delete;

  // Whether the bag could swap them now (it changes nothing).
  [[nodiscard]] virtual TradeCheck check(std::span<const TradeItem> give,
                                         std::span<const TradeItem> get) const = 0;
  // Swaps them at once: all of it, or nothing when it cannot (the check's answer).
  virtual TradeCheck apply(std::span<const TradeItem> give, std::span<const TradeItem> get) = 0;
  // Undoes the last swap applied (the bag is held from the swap to the trade's close, so nothing
  // else touched those items).
  virtual void undo() = 0;
};

// One player's view of the table of its trade: the host's last state, with this player's own
// offer as it last set it, and the answer, offer and confirmation it puts on it.
class TradeTable {
public:
  explicit TradeTable(PlayerId self) : self_{self} {}

  [[nodiscard]] PlayerId self() const { return self_; }
  [[nodiscard]] std::optional<Message> answer(bool accept);
  // The player's whole offer (it shows at once; the host's next state confirms it).
  [[nodiscard]] std::optional<Message> offer(std::vector<TradeItem> items);
  [[nodiscard]] std::optional<Message> confirm(bool confirmed);
  // The trade this player is in, as the host's last state showed it, with this player's own offer
  // as it last set it.
  [[nodiscard]] const std::optional<TradeState>& state() const { return state_; }
  // This player's side of the table (0 the asker, 1 the asked), when in a trade.
  [[nodiscard]] std::optional<std::size_t> side() const;
  [[nodiscard]] const std::vector<TradeItem>& ownOffer() const { return draft_; }
  // Whether a confirmation can be sent now (the open table, with this player's last offer in it).
  [[nodiscard]] bool canConfirm() const;

protected:
  // The host's state of this player's trade; false for one not its own.
  bool hear(const TradeState& update);
  void clearTable();

private:
  PlayerId self_;
  std::optional<TradeState> state_;
  std::vector<TradeItem> draft_;
  // An offer sent and not yet in a state from the host: a confirmation waits for it, so it never
  // confirms a revision older than what the player sees.
  bool offerInFlight_ = false;
};

// One player's side of its trades: it turns what the player does into messages for the host and
// answers the host's prepares and commits on its own bag. The host's own party runs the same way,
// fed by the app instead of the link.
class TradeParty : private TradeTable {
public:
  explicit TradeParty(PlayerId self) : TradeTable{self} {}

  using TradeTable::self;
  // What the player does: each gives the message for the host, none when it makes no sense now
  // (an ask while in a trade, an offer outside the open table, a confirm of nothing...).
  [[nodiscard]] std::optional<Message> ask(PlayerId with);
  using TradeTable::answer;
  using TradeTable::confirm;
  using TradeTable::offer;
  [[nodiscard]] std::optional<Message> cancel();

  // A trade message from the host: the replies to send back.
  [[nodiscard]] std::vector<Message> receive(const Message& message, TradeBag& bag);
  // The host is gone: the trade with it (an applied swap stays: nothing more will come).
  void hostLeft();

  using TradeTable::canConfirm;
  using TradeTable::ownOffer;
  using TradeTable::side;
  using TradeTable::state;
  // Waiting for the host to take its ask.
  [[nodiscard]] bool asking() const { return ask_.whom().has_value(); }
  [[nodiscard]] std::optional<PlayerId> askingWhom() const { return ask_.whom(); }
  // Whether the bag is held (from the host's prepare to the close): nothing may change it.
  [[nodiscard]] bool holdsBag() const { return prepared_.has_value(); }
  // The trade that closed, once.
  [[nodiscard]] std::optional<TradeClosed> takeClosed();

private:
  void hearState(const TradeState& update, std::vector<Message>& replies);
  // The host's commit: the swap applied on the bag (once per trade), and the reply.
  [[nodiscard]] TradeReply apply(const TradeCommit& commit, TradeBag& bag);
  void close();

  // The player called off its ask before the host took it: the trade it gets is cancelled.
  PendingAsk ask_;
  // The swap the host's prepare named, until the close; and the trade applied on the bag.
  std::optional<TradePrepare> prepared_;
  std::optional<std::uint32_t> applied_;
  std::optional<TradeClosed> closed_;
};

} // namespace dwe::game::coop
