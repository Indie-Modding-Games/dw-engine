#pragma once

#include <ContentPrints.hpp>
#include <CoopProtocol.hpp>

#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::game::coop {

struct SpeciesMail {
  PlayerId to = HostPlayerId;
  Message message;
};

// A species in play that some game of the session lacks, or has another version of.
struct SpeciesNotice {
  std::string species;
  std::string name;
  bool differs = false;
  bool wild = false;
};

// What a SpeciesDesk keeps.
struct SpeciesDeskState {
  // A species and its print.
  using Lacked = std::pair<std::string, std::string>;

  net::ContentPrints own;
  PlayerId self = HostPlayerId;
  std::string told;
  // The host's: who is in, each player's partner, the wild ones, and what each guest answered that
  // it lacks (true: it has another version).
  std::set<PlayerId> guests;
  std::map<PlayerId, SpeciesBrought> partners;
  std::vector<SpeciesBrought> wild;
  std::map<PlayerId, std::map<Lacked, bool>> answers;
  // Every installed species this game was told of.
  std::map<std::string, SpeciesBrought, std::less<>> known;
  std::vector<SpeciesGap> gaps;
  std::set<std::string, std::less<>> noticed;
  std::vector<SpeciesNotice> notices;
  std::vector<SpeciesMail> mail;
};

// The installed species in play in a room, on either side of it: each player's partner and the wild
// ones on the host's map (docs/architecture/multiplayer.md, "Installed species"). Every game
// compares those with its own; the host gathers who lacks what and tells everybody. The rest of
// the installed species never matter.
class SpeciesDesk {
public:
  explicit SpeciesDesk(net::ContentPrints own = {}) { s_.own = std::move(own); }

  // A new room, with nothing in play yet.
  void open(PlayerId self);
  // On the host: a guest came in, or went.
  void join(PlayerId guest);
  void leave(PlayerId guest);
  // This player's partner now; `again` tells it even if it was told already (a new link).
  void bring(std::string_view species, bool again = false);
  // On the host: a species that lives on its map.
  void meetWild(std::string_view species);
  void receive(PlayerId from, const Message& message);

  [[nodiscard]] std::vector<SpeciesMail> takeMail() { return std::exchange(s_.mail, {}); }
  // One for each species, the first time it is in a gap.
  [[nodiscard]] std::vector<SpeciesNotice> takeNotices() { return std::exchange(s_.notices, {}); }
  [[nodiscard]] const std::vector<SpeciesGap>& gaps() const { return s_.gaps; }
  // Whether the player's partner fights apart from the others'.
  [[nodiscard]] bool apart(PlayerId player) const;
  // The stage of a species in play that this game does not have.
  [[nodiscard]] std::optional<std::int32_t> missingLevel(std::string_view species) const;
  [[nodiscard]] std::string nameOf(std::string_view species) const;
  [[nodiscard]] const net::ContentPrints& own() const { return s_.own; }

private:
  void take(const SpeciesBrought& brought);

  SpeciesDeskState s_;
};

} // namespace dwe::game::coop
