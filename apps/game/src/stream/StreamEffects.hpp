#pragma once

#include <CoreError.hpp>

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace dwe::app::stream {

// Stream effects (apps/docs/modules/apps/game.md, «Stream effects»): the viewers of a stream vote
// on, or pay for, small changes to the game. The effects are pack data (stream/effects), each a few
// console lines the game runs, as the developer menu's pages do.
inline constexpr std::string_view StreamEffectsAsset = "stream/effects";
inline constexpr std::string_view StreamEffectsSetting = "stream_effects";

inline constexpr int StreamDefaultCooldown = 120;

struct StreamEffect {
  std::string id;
  // The overlay's name; the game's own screens use the stream_effects.<id> text when it exists.
  std::string name;
  std::vector<std::string> lines;
  // Run after `seconds` when the effect only lasts a while.
  std::vector<std::string> undo;
  int seconds = 0;
  int cooldown = StreamDefaultCooldown;
  // The smallest donation that fires it at once; 0 means donations cannot pick it.
  int donation = 0;
};

struct StreamCatalog {
  int voteSeconds = 60;
  std::size_t choices = 3;
  std::vector<StreamEffect> effects;

  [[nodiscard]] const StreamEffect* find(std::string_view id) const;
};

[[nodiscard]] core::Result<StreamCatalog> parseStreamCatalog(std::string_view yaml);

// A console line an effect may run: one of the care and partner commands with a plain argument.
[[nodiscard]] bool streamLineAllowed(std::string_view line);

// What the streamer's bot writes into the inbox, one line each:
//   vote <viewer> <choice>            a number on the vote or an effect id
//   donate <viewer> <amount> [effect] a donation, optionally naming an effect
//   trigger <viewer> <effect>         fires an effect now (a channel reward)
struct StreamVote {
  std::string viewer;
  std::string choice;
};
struct StreamDonation {
  std::string viewer;
  double amount = 0.0;
  std::string effect;
};
struct StreamTrigger {
  std::string viewer;
  std::string effect;
};
using StreamEvent = std::variant<StreamVote, StreamDonation, StreamTrigger>;

[[nodiscard]] std::optional<StreamEvent> parseStreamLine(std::string_view line);

struct StreamFired {
  std::string effect;
  std::string viewer;
  // vote, donation or trigger.
  std::string reason;
};

// One vote after another over the effects that are not cooling down; donations and triggers fire
// at once when the effect allows it. Time only moves while a game is played.
class StreamRound {
public:
  explicit StreamRound(StreamCatalog catalog);

  std::vector<StreamFired> update(double seconds, std::span<const StreamEvent> events);

  [[nodiscard]] const StreamCatalog& catalog() const { return catalog_; }
  [[nodiscard]] const std::vector<std::string>& choices() const { return ballot_.choices; }
  [[nodiscard]] const std::vector<int>& tallies() const { return ballot_.tallies; }
  [[nodiscard]] double secondsLeft() const { return ballot_.left; }
  [[nodiscard]] const std::vector<StreamDonation>& donations() const { return donations_; }

private:
  void startVote();
  void vote(const StreamVote& vote);
  std::optional<StreamFired> donate(const StreamDonation& donation);
  std::optional<StreamFired> trigger(const StreamTrigger& trigger);
  [[nodiscard]] bool cooling(std::string_view id) const;
  void cool(std::string_view id);

  StreamCatalog catalog_;
  std::vector<double> cooldowns_;
  struct Ballot {
    std::vector<std::string> choices;
    std::vector<int> tallies;
    std::vector<std::string> voters;
    double left = 0.0;
  };
  Ballot ballot_;
  std::vector<StreamDonation> donations_;
  std::size_t next_ = 0;
};

} // namespace dwe::app::stream
