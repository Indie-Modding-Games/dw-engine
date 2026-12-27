#pragma once

#include <PlatformWindow.hpp>

#include <string>
#include <vector>

#include "autotest/Autotest.hpp"
#include "flow/PlayFlow.hpp"
#include "loop/FrameState.hpp"
#include "text_input_focus.hpp"

namespace dwe::routing {
class CommandRouter;
}

namespace dwe::app {

class CardDeckScreen;
class ControlsController;
class CoopLink;
class FrameStats;
class MouseSteering;
class NewGameFlow;
class PlatformShell;
class SettingsApply;
class TitleScreen;
class VersusLink;
struct TouchControls;

// Each frame's input: the route's events, the window's and the touch controls', handed to the
// debug UI, the UI, the input and the mouse walk, and the keyboard's text to a naming box.
class EventPump {
public:
  struct Deps {
    platform::Platform& platform;
    PlatformShell& shell;
    ui::Ui& ui;
    input::InputState& input;
    script::ScriptVm& scripts;
    screens::ScreenSettings& partnerStatus;
    FrameStats& frameStats;
    const Options& options;
    Autotest* autotest;
    TouchControls& touch;
    PlayFlow& flow;
    MouseSteering& mouse;
    SettingsApply& settings;
    NewGameFlow& newGame;
    VersusLink& versus;
    CoopLink& coop;
    TitleScreen& title;
    routing::CommandRouter& router;
    CardDeckScreen* cardDeck;
    ControlsController& controls;
  };
  // The keyboard's text this frame, for a naming box (Window::setTextInput).
  struct Typed {
    std::string text;
    bool enter = false;
  };

  EventPump(const Deps& deps, FrameState& state);

  // The route's frame: false when it is over and nothing keeps the game up.
  [[nodiscard]] bool routeFrame(bool routeContinues);
  void poll();
  [[nodiscard]] Typed handleEvents();
  void type(const Typed& typed);
  [[nodiscard]] AutotestHost& host() { return host_; }

private:
  Deps deps_;
  FrameState& state_;
  AutotestHost host_;
  std::vector<platform::Event> events_;
  TextInputFocus textInputFocus_;
};

} // namespace dwe::app
