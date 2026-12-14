#pragma once

#include <vector>

#include "coop/lobby/CoopConnection.hpp"
#include "net/CoopContext.hpp"

namespace dwe::app {

// The co-op game's gameplay bridges, kept in step with the room every tick: a player that went
// loses its bridge (and its body), one that came in gets one, each guest gets its body in the
// host's field, and every bridge is polled.
class CoopPeerSync {
public:
  explicit CoopPeerSync(CoopContext& context) : ctx_{context} {}

  void tick();

private:
  using Guests = std::vector<CoopConnection::Guest>;

  [[nodiscard]] bool gone(const CoopPeer& peer, const PlaySession* play,
                          const Guests& guestsIn) const;
  bool dropGone(PlaySession* play, const Guests& guestsIn);
  void forget(const CoopPeer& peer, PlaySession* play);
  void dropBodies(PlaySession& play, game::field::PlayerId gone);
  void noticeLoss(const CoopPeer& peer, PlaySession* play);
  void endLinks(PlaySession* play);
  void clearAfterGame(PlaySession* play);
  void join(PlaySession* play, const Guests& guestsIn);
  void hostJoins(PlaySession* play, const Guests& guestsIn, net::Millis joinedAt);
  void addGuest(PlaySession* play, const CoopConnection::Guest& guest, net::Millis joinedAt);
  void guestJoins(PlaySession* play);
  void attachGuests(PlaySession* play);
  // Whether it tried to add the guest this frame (one a frame).
  bool attach(CoopPeer& peer, PlaySession& play);
  void poll(PlaySession* play);
  // This player's name in the room: its profile's, else its game's tamer (#499).
  [[nodiscard]] std::string ownName(PlaySession* play) const;
  // An unnamed profile tells the others the tamer of the game it plays, once.
  void shareName(PlaySession* play, const Guests& guestsIn);
  // The names the others told after their hello reach their labels and the roster.
  void refreshNames(const Guests& guestsIn);

  CoopContext& ctx_;
};

} // namespace dwe::app
