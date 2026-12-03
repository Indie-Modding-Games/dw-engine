#pragma once

#include <dwe/game/coop/protocol.hpp>

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::game::coop {

// Friendly duels between two players of the session (#458; apps/docs/architecture/coop-combat.md,
// "Friendly duels"). The host's DuelBroker referees every challenge and knows the one duel that
// fights; each player's DuelParty (the host's own too) keeps its side. The battle itself is the
// host's shared co-op battle, which the app starts when the broker says so and reports back.

// In game ticks (60 a second).
inline constexpr std::uint64_t DuelAskTicks = std::uint64_t{DuelAskSeconds} * 60;

// Why a player cannot duel now, besides standing elsewhere.
enum class DuelBlock : std::uint8_t { None, Battling, Busy, Asleep, Reborn };

// What the broker knows of a player of the session: the map it stands on (empty between maps) and
// what keeps it from a duel.
struct DuelPlace {
  PlayerId player = HostPlayerId;
  std::string map;
  DuelBlock block = DuelBlock::None;
};
using DuelWorld = std::span<const DuelPlace>;

// A message for one player (the host's own party gets its own from the app, not the link).
struct DuelMail {
  PlayerId to = HostPlayerId;
  Message message;

  friend bool operator==(const DuelMail&, const DuelMail&) = default;
};

struct DuelBlocked {
  DuelOutcome outcome = DuelOutcome::Busy;
  PlayerId by = HostPlayerId;

  friend bool operator==(const DuelBlocked&, const DuelBlocked&) = default;
};

// Why the two cannot duel now on `arena` (the map the host's game runs its battles on, empty
// during a map change); none when both can. The challenger is checked first.
[[nodiscard]] std::optional<DuelBlocked> duelBlocked(DuelWorld world, std::string_view arena,
                                                     std::array<PlayerId, 2> players);

// The host's referee. It holds no battle: it numbers the duels, keeps each challenge and judges
// every message by who sent it. A player is in one duel at a time, and one duel fights at a time.
class DuelBroker {
public:
  // A duel message from player `from` (the host's own party's too) at game tick `now`.
  [[nodiscard]] std::vector<DuelMail> receive(PlayerId from, const Message& message,
                                              DuelWorld world, std::string_view arena,
                                              std::uint64_t now);
  // Once per tick: an unanswered challenge expires; one whose players went apart, left or got
  // into a battle closes; a fighting duel whose player left its map closes as that player's loss
  // (takeForfeit).
  [[nodiscard]] std::vector<DuelMail> tick(DuelWorld world, std::string_view arena,
                                           std::uint64_t now);
  // A player left the session: its duel closes now (a fighting one as its loss, takeForfeit).
  [[nodiscard]] std::vector<DuelMail> leave(PlayerId player);

  // The duel the app has to start now, once: its id and players (0 the challenger).
  [[nodiscard]] std::optional<DuelState> takeStart();
  // The app could not start that battle.
  [[nodiscard]] std::vector<DuelMail> failed(std::uint32_t duel);
  // The duel's battle ended: `winner` won, none for a draw.
  [[nodiscard]] std::vector<DuelMail> finished(std::uint32_t duel, std::optional<PlayerId> winner);
  // The player whose fighting duel just closed because it left: the app ends the battle as its
  // loss.
  [[nodiscard]] std::optional<PlayerId> takeForfeit();

  [[nodiscard]] std::optional<DuelState> duelOf(PlayerId player) const;
  // The duel that fights now.
  [[nodiscard]] std::optional<DuelState> fighting() const;
  [[nodiscard]] std::size_t open() const { return duels_.size(); }

private:
  struct Challenge {
    DuelState state;
    std::uint64_t since = 0;
  };

  [[nodiscard]] Challenge* challengeOf(PlayerId player);
  void ask(PlayerId from, const DuelAsk& ask, DuelWorld world, std::string_view arena,
           std::uint64_t now, std::vector<DuelMail>& out);
  void broadcast(const DuelState& state, std::vector<DuelMail>& out) const;
  void close(std::uint32_t duel, DuelOutcome outcome, PlayerId by, std::vector<DuelMail>& out,
             std::optional<PlayerId> gone = std::nullopt);

  std::uint32_t next_ = 1;
  std::map<std::uint32_t, Challenge> duels_;
  std::optional<DuelState> start_;
  std::optional<PlayerId> forfeit_;
};

// One player's side of its duels: it turns what the player does into messages for the host and
// keeps the duel the host's last state showed.
class DuelParty {
public:
  explicit DuelParty(PlayerId self) : self_{self} {}

  [[nodiscard]] PlayerId self() const { return self_; }

  // What the player does: each gives the message for the host, none when it makes no sense now.
  [[nodiscard]] std::optional<Message> ask(PlayerId with);
  // A no says why: Refused for the player's own, its reason when its game cannot duel now.
  [[nodiscard]] std::optional<Message> answer(bool accept,
                                              DuelOutcome reason = DuelOutcome::Refused);
  [[nodiscard]] std::optional<Message> cancel();

  // A duel message from the host.
  void receive(const Message& message);
  // The host is gone: so is the duel.
  void hostLeft();

  [[nodiscard]] const std::optional<DuelState>& state() const { return state_; }
  // This player's side (0 the challenger, 1 the challenged), when in a duel.
  [[nodiscard]] std::optional<std::size_t> side() const;
  [[nodiscard]] std::optional<PlayerId> other() const;
  // A challenge for this player waits for its answer.
  [[nodiscard]] bool invited() const;
  // This player's challenge waits for the host or the other's answer.
  [[nodiscard]] bool asking() const;
  [[nodiscard]] std::optional<PlayerId> askingWhom() const { return asking_; }
  [[nodiscard]] bool fighting() const { return state_ && state_->phase == DuelPhase::Fighting; }
  // The duel that closed, once.
  [[nodiscard]] std::optional<DuelClosed> takeClosed();

private:
  PlayerId self_;
  std::optional<PlayerId> asking_;
  std::optional<DuelState> state_;
  std::optional<DuelClosed> closed_;
  bool answered_ = false;
  bool cancelAsked_ = false;
};

} // namespace dwe::game::coop
