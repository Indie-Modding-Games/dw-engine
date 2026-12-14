#pragma once

#include <CoopProtocol.hpp>

#include <cstdint>
#include <functional>
#include <optional>
#include <string>

namespace dwe::game::coop {

// The host's answer to a guest's hello (CoopLink::admit): the seat it gets, or why not.
struct Admission {
  RejectReason refused = RejectReason::None;
  PlayerId id = GuestPlayerId;
  // The seat's key for the welcome (Welcome::seatKey).
  std::uint64_t seatKey = 0;
};

// The handshake of a coop link and the seat it gives: who this side says it is (identity, species
// catalog, name) and, once the host's welcome is in, the players on both ends and the seat's key.
class LinkSeat {
public:
  // `catalogHash`: this side's species catalog (Hello::catalogHash); empty compares with nothing.
  LinkSeat(Identity identity, std::string catalogHash, std::string playerName,
           PlayerId guestId = GuestPlayerId);

  [[nodiscard]] std::optional<PlayerId> remotePlayer() const { return remote_.player; }
  // This side's own player id: the host's, or the one the host's welcome gave this guest.
  [[nodiscard]] PlayerId localPlayer() const { return localPlayer_; }
  // On the host: the id this link's guest gets in the welcome. A room of up to four players keeps
  // a link waiting for its next guest and gives it the lowest free id until that guest says hello
  // (#352); once welcomed it no longer changes.
  [[nodiscard]] PlayerId guestId() const { return guestId_; }
  // On the host: who decides the seat of this link's guest once its hello says who it is (a guest
  // coming back with its seat key, a new player while the game is under way). Without it the
  // guest gets guestId() and no seat key.
  void admit(std::function<Admission(const Hello&)> decide) { admission_ = std::move(decide); }
  // The key to this link's seat: the one its welcome gave (on either side); 0 before it, or from
  // an older host.
  [[nodiscard]] std::uint64_t seatKey() const { return seatKey_; }
  // The other player's name (its online profile): the guest's, from its hello, on the host; the
  // host's, from its welcome, on the guest. Empty until the link is ready, or from an older host.
  [[nodiscard]] const std::string& remoteName() const { return remote_.name; }

protected:
  // The guest's hello; `rejoinKey`: the seat key of the room it dropped from (0: new).
  [[nodiscard]] Hello hello(std::uint64_t rejoinKey) const;
  void assign(PlayerId guestId) { guestId_ = guestId; }
  // The other player's name told after the hello (PlayerName).
  void rename(std::string name) { remote_.name = std::move(name); }
  // The host's welcome for a guest's hello: accepted, that guest is the remote player.
  [[nodiscard]] Welcome welcome(const Hello& hello);
  // The guest takes the host's accepted welcome; false for one that does not fit.
  [[nodiscard]] bool welcomed(const Welcome& welcome);

private:
  Identity identity_;
  std::string catalogHash_;
  // This side's own name, told to the guest (on the host).
  std::string playerName_;
  std::function<Admission(const Hello&)> admission_;
  PlayerId guestId_ = GuestPlayerId;
  PlayerId localPlayer_ = HostPlayerId;
  std::uint64_t seatKey_ = 0;
  struct Remote {
    std::optional<PlayerId> player;
    std::string name;
  } remote_;
};

} // namespace dwe::game::coop
