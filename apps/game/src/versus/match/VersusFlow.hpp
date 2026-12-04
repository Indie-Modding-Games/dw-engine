#pragma once

#include <dwe/net/peer_link.hpp>
#include <dwe/net/room_session.hpp>
#include <dwe/screens/screen_settings.hpp>
#include <dwe/session/versus_series.hpp>

#include <optional>
#include <string_view>
#include <utility>

#include "versus/match/VersusFlowDesc.hpp"
#include "versus/match/VersusFlowState.hpp"

namespace dwe::app {

// The screens of an online versus series (apps/docs/modules/apps/game.md, «Online versus»), without
// the UI: a menu to host or join, the host's series length and its room code, the guest's code
// entry, the pick of a save and of its registered partners, the battles with this side's commands,
// the result of each and the series' end, and what went wrong when it ends early.
// It takes the document's actions and the keyboard's text, and gives the settings the document
// shows. Nothing here writes a save.
class VersusFlow {
public:
  using View = VersusView;

  explicit VersusFlow(VersusFlowDesc desc);
  ~VersusFlow();
  VersusFlow(const VersusFlow&) = delete;
  VersusFlow& operator=(const VersusFlow&) = delete;

  // Starts again at the menu, with no link.
  void open();
  [[nodiscard]] View view() const { return state_.view; }
  // Once per series that ended with a winner: whether this side won (a drawn series gives none).
  std::optional<bool> takeOutcome() { return std::exchange(state_.outcome, std::nullopt); }
  // Gives the battles their view once it is built (the screen builds its arena while the players
  // link, not when the menu opens); before a series starts.
  void attachView(VersusBattleView* view) { state_.desc.view = view; }
  // Whether the player left the versus screens (back to the title).
  [[nodiscard]] bool closed() const { return state_.closed; }
  // Whether the view takes the keyboard's text (the guest's code entry).
  [[nodiscard]] bool takesText() const { return state_.view == View::JoinEntry; }

  // A document action: up, down, left, right, confirm, cancel, or a row's "pick:<n>".
  void act(std::string_view action);
  // The keyboard's text of a frame, and whether Enter was pressed.
  void type(std::string_view text, bool enter);
  // Once per game tick (60 a second): the network, and every third tick a battle frame.
  void tick(net::Millis now);

  [[nodiscard]] screens::ScreenSettings settings() const;
  [[nodiscard]] const session::VersusSeries* series() const {
    return state_.series ? &*state_.series : nullptr;
  }
  // The room of the last series hosted or joined (nullptr before the first): its phase follows
  // the link, the lineups and the battles, and closes when the series ends or the player leaves.
  [[nodiscard]] const net::RoomSession* room() const {
    return state_.room ? &*state_.room : nullptr;
  }

private:
  VersusFlowState state_;
};

} // namespace dwe::app
