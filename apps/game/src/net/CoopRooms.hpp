#pragma once

#include <dwe/game/modes/mode_catalog.hpp>
#include <dwe/render/screen_fade.hpp>

#include <functional>
#include <optional>
#include <string>
#include <string_view>

#include "coop/lobby/CoopLobbyEvents.hpp"
#include "flow/title/TitleScreen.hpp"
#include "net/CoopContext.hpp"
#include "net/CoopRoomCommands.hpp"
#include "routes/CommandPort.hpp"
#include "versus/match/VersusScreen.hpp"

namespace dwe::app {

// The co-op and online rooms around the games: the player's profile and the room's saved
// settings, the rooms' commands, the room's start of a game and the end of a guest's game when
// its host's room goes.
class CoopRooms final : public CommandPort {
public:
  struct Deps {
    TitleScreen& title;
    VersusScreen& versus;
    render::ScreenFade& fade;
    const game::modes::ModeCatalog& modes;
    std::function<void(const PlayStart&)> start;
  };

  CoopRooms(Deps deps, CoopContext& context)
      : deps_{std::move(deps)}, ctx_{&context},
        commands_{
            {.title = deps_.title, .context = context, .keepProfile = [this] { keepProfile(); }}} {}

  void restoreSettings();
  void applyProfile();
  // The room's start of a game, when the host started one.
  void remoteStart();
  // The lobby's events (CoopLobbyEvents.hpp): its host's world here, the rest for its commands.
  void onEvent(const CoopHostWorldArrived& arrived) { hostWorld_ = arrived.saveText; }
  template <class Event>
  void onEvent(const Event& event) {
    commands_.onEvent(event);
  }
  // The co-op lobby's and the online rooms' commands, which the rooms always take.
  [[nodiscard]] bool takes(contract::CommandId /*id*/) const override { return true; }
  void act(contract::CommandId id, const ui::UiValue& value) override;
  // The title's start, when a room asked for a save: nullopt when the room took it, else whether
  // this game hosts the co-op one.
  [[nodiscard]] std::optional<bool> hostsStart(const PlayStart& start);
  void gameStarted(const PlayStart& start, PlaySession& play);
  // A guest's game ends when its host's room went.
  void leaveIfHostLeft();
  [[nodiscard]] bool takesText() const;
  void type(std::string_view text, bool enter);

private:
  void keepProfile();
  void followHost(PlaySession& play);

  Deps deps_;
  CoopContext* ctx_;
  CoopRoomCommands commands_;
  std::optional<std::string> hostWorld_;
};

} // namespace dwe::app
