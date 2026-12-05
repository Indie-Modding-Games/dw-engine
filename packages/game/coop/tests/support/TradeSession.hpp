#pragma once

#include <CoopProtocol.hpp>
#include <CoopTrade.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace dwe::game::coop::test {

// A bag of item counts with room for a few kinds of item (a stand-in for the game's inventory).
class TestBag final : public TradeBag {
public:
  explicit TestBag(std::map<std::string, int> items, std::size_t kinds = 10)
      : items_{std::move(items)}, kinds_{kinds} {}

  [[nodiscard]] TradeCheck check(std::span<const TradeItem> give,
                                 std::span<const TradeItem> get) const override {
    auto trial = items_;
    return swapOn(trial, give, get);
  }
  TradeCheck apply(std::span<const TradeItem> give, std::span<const TradeItem> get) override {
    auto trial = items_;
    const TradeCheck check = swapOn(trial, give, get);
    if (check == TradeCheck::Ok) {
      before_ = std::exchange(items_, std::move(trial));
      ++applied;
    }
    return check;
  }
  void undo() override {
    items_ = before_;
    ++undone;
  }

  [[nodiscard]] const std::map<std::string, int>& items() const { return items_; }
  // Something else changed the bag between the check and the swap.
  void set(const std::string& item, int count) { items_[item] = count; }

  int applied = 0;
  int undone = 0;

private:
  TradeCheck swapOn(std::map<std::string, int>& trial, std::span<const TradeItem> give,
                    std::span<const TradeItem> get) const {
    for (const TradeItem& item : give) {
      if (item.item == "key") {
        return TradeCheck::Untradeable;
      }
      auto found = trial.find(item.item);
      if (found == trial.end() || found->second < item.count) {
        return TradeCheck::Missing;
      }
      found->second -= item.count;
      if (found->second == 0) {
        trial.erase(found);
      }
    }
    for (const TradeItem& item : get) {
      trial[item.item] += item.count;
    }
    return trial.size() > kinds_ ? TradeCheck::NoRoom : TradeCheck::Ok;
  }

  std::map<std::string, int> items_;
  std::map<std::string, int> before_;
  std::size_t kinds_;
};

// The host's broker and up to four players' parties and bags, wired as the app wires them: the
// parties' messages go to the broker, its mails to their party, and their replies back, until
// nothing is left in flight. `held` keeps mails for a player instead (a slow link).
struct Session {
  TradeBroker broker;
  std::vector<TradePlace> places;
  std::map<PlayerId, TradeParty> parties;
  std::map<PlayerId, TestBag> bags;
  std::map<PlayerId, std::vector<Message>> held;
  std::optional<PlayerId> holding;

  void join(PlayerId id, std::map<std::string, int> items, std::size_t kinds = 10) {
    places.push_back({.player = id, .map = "town"});
    parties.emplace(id, TradeParty{id});
    bags.emplace(std::piecewise_construct, std::forward_as_tuple(id),
                 std::forward_as_tuple(std::move(items), kinds));
  }
  void drop(PlayerId id) {
    std::erase_if(places, [&](const TradePlace& place) { return place.player == id; });
    parties.erase(id);
    held.erase(id);
    deliver(broker.leave(id));
  }
  TradePlace& place(PlayerId id) {
    for (TradePlace& place : places) {
      if (place.player == id) {
        return place;
      }
    }
    FAIL("no such player");
    return places.front();
  }
  void send(PlayerId from, const std::optional<Message>& message) {
    REQUIRE(message.has_value());
    deliver(broker.receive(from, *message, places));
  }
  void deliver(std::vector<TradeMail> mails) {
    for (TradeMail& mail : mails) {
      if (holding == mail.to) {
        held[mail.to].push_back(std::move(mail.message));
        continue;
      }
      auto party = parties.find(mail.to);
      if (party == parties.end()) {
        continue;
      }
      for (const Message& reply : party->second.receive(mail.message, bags.at(mail.to))) {
        deliver(broker.receive(mail.to, reply, places));
      }
    }
  }
  // Hands a held player its mails; `keepHolding` holds what they bring about for it again.
  void release(PlayerId id, bool keepHolding = false) {
    holding = keepHolding ? std::optional{id} : std::nullopt;
    for (const Message& message : std::exchange(held[id], {})) {
      for (const Message& reply : party(id).receive(message, bag(id))) {
        deliver(broker.receive(id, reply, places));
      }
    }
  }
  void tick() { deliver(broker.tick(places)); }
  TradeParty& party(PlayerId id) { return parties.at(id); }
  TestBag& bag(PlayerId id) { return bags.at(id); }

  // From the ask to both confirmations of these offers.
  void open(PlayerId asker, PlayerId asked) {
    send(asker, party(asker).ask(asked));
    send(asked, party(asked).answer(true));
  }
  // Both offers and the first confirmation; `holdSecond` holds the second player's mails before
  // its confirmation freezes the table.
  void agree(PlayerId first, std::vector<TradeItem> firstGives, PlayerId second,
             std::vector<TradeItem> secondGives, bool holdSecond = false) {
    if (!firstGives.empty()) {
      send(first, party(first).offer(std::move(firstGives)));
    }
    if (!secondGives.empty()) {
      send(second, party(second).offer(std::move(secondGives)));
    }
    send(first, party(first).confirm(true));
    if (holdSecond) {
      holding = second;
    }
    send(second, party(second).confirm(true));
  }
};

inline std::optional<TradeOutcome> outcome(TradeParty& party) {
  const auto closed = party.takeClosed();
  return closed ? std::optional{closed->outcome} : std::nullopt;
}

} // namespace dwe::game::coop::test
