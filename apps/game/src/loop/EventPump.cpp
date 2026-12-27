#include "loop/EventPump.hpp"

#include <CoreLog.hpp>
#include <DebugUi.hpp>
#include <InputKeys.hpp>
#include <MouseSteering.hpp>
#include <RhiDevice.hpp>

#include <SDL3/SDL_events.h>

#include <algorithm>

#include "card_deck/CardDeckScreen.hpp"
#include "common.hpp"
#include "controls/ControlsController.hpp"
#include "core/settings/SettingsApply.hpp"
#include "flow/NewGameFlow.hpp"
#include "flow/title/TitleScreen.hpp"
#include "frame_stats.hpp"
#include "net/CoopLink.hpp"
#include "net/VersusLink.hpp"
#include "platform/PlatformShell.hpp"
#include "platform/TouchControls.hpp"
#include "play/session/PlaySession.hpp"
#include "touch/finger_events.hpp"
#include "walk_control.hpp"

namespace dwe::app {

namespace {

bool isPointerOrKeyEvent(const SDL_Event& event) {
  switch (event.type) {
  case SDL_EVENT_KEY_DOWN:
  case SDL_EVENT_KEY_UP:
  case SDL_EVENT_TEXT_INPUT:
  case SDL_EVENT_MOUSE_MOTION:
  case SDL_EVENT_MOUSE_BUTTON_DOWN:
  case SDL_EVENT_MOUSE_BUTTON_UP:
  case SDL_EVENT_MOUSE_WHEEL:
    return true;
  default:
    return false;
  }
}

bool isPointerOrKey(const platform::Event& event) {
  return std::holds_alternative<platform::KeyChanged>(event) ||
         std::holds_alternative<platform::MouseMoved>(event) ||
         std::holds_alternative<platform::MouseButtonChanged>(event) ||
         std::holds_alternative<platform::MouseWheelMoved>(event);
}

} // namespace

EventPump::EventPump(const Deps& deps, FrameState& state)
    : deps_{deps}, state_{state}, host_{.platform = &deps.platform,
                                        .window = &deps.shell.window(),
                                        .renderer = &deps.shell.renderer(),
                                        .device = &deps.shell.device(),
                                        .scene = nullptr,
                                        .ui = &deps.ui,
                                        .input = &deps.input,
                                        .stats = &deps.frameStats,
                                        .scripts = &deps.scripts,
                                        .partner = &deps.partnerStatus,
                                        .story = nullptr,
                                        .fishing = nullptr,
                                        .saves = deps.options.saves} {}

bool EventPump::routeFrame(bool routeContinues) {
  events_.clear();
  if (deps_.autotest && !state_.routeOver) {
    const PlaySession* play = deps_.flow.playing();
    deps_.partnerStatus = play != nullptr ? play->partnerStatus() : screens::ScreenSettings{};
    host_.scene = play != nullptr ? &play->scene() : nullptr;
    host_.story = play != nullptr ? play->storyState() : nullptr;
    host_.fishing = play != nullptr ? play->fishingWater() : nullptr;
    deps_.autotest->frame(host_, state_.ticksRun, deps_.platform.nowSeconds(), events_);
    if (deps_.autotest->finished()) {
      if (!routeContinues) {
        return false;
      }
      state_.routeOver = true;
      core::logInfo("control: the route is over; the game stays up for the control channel");
    }
  }
  return true;
}

void EventPump::poll() {
  // During an autotest the route is the only player: the desktop's own mouse and keyboard
  // (someone using the computer, the pointer resting over the window) would move the pointer
  // under a click or a hold.
  const std::size_t injected = events_.size();
  const platform::PixelSize windowPixels = deps_.shell.window().pixelSize();
  deps_.touch.motion.update(deps_.flow.playing());
  deps_.touch.dsPanel.measure(windowPixels);
  deps_.touch.safeArea.measure(deps_.shell.window());
  deps_.touch.safeArea.publish(deps_.ui, deps_.touch.dsPanel.open());
  deps_.touch.hud.prepare({.ds = deps_.touch.dsPanel,
                           .window = windowPixels,
                           .safeInsets = deps_.touch.safeArea.insets(),
                           .nowSeconds = deps_.platform.nowSeconds(),
                           .events = events_});
  deps_.platform.pollEvents(events_, [&](const SDL_Event& raw) {
    if (!deps_.autotest || !isPointerOrKeyEvent(raw)) {
      deps_.shell.debugUi().handleRawEvent(raw);
    }
    deps_.touch.hud.handleRaw(raw, events_);
    if (PlaySession* play = deps_.flow.playing()) {
      if (const auto finger = touch::fingerEventOf(raw)) {
        play->mapTouch(*finger, {windowPixels.width, windowPixels.height});
      }
    }
    if (deps_.touch.hud.visible()) {
      textInputFocus_.noteTouch(raw);
    }
  });
  deps_.touch.hud.update({.events = events_,
                          .input = deps_.input,
                          .ui = deps_.ui,
                          .router = deps_.router,
                          .play = deps_.flow.playing()});
  if (deps_.autotest) {
    const auto real = std::ranges::remove_if(
        events_.begin() + static_cast<std::ptrdiff_t>(injected), events_.end(), isPointerOrKey);
    events_.erase(real.begin(), real.end());
  }
}

EventPump::Typed EventPump::handleEvents() {
  Typed typed;
  deps_.controls.advance(deps_.platform.nowSeconds());
  for (const platform::Event& event : events_) {
    if (deps_.controls.take(event)) {
      continue;
    }
    if (const auto* text = std::get_if<platform::TextTyped>(&event)) {
      typed.text += text->text;
      continue;
    }
    if (const auto* key = std::get_if<platform::KeyChanged>(&event);
        key != nullptr && key->key == input::keys::Return && key->down && !key->repeat) {
      typed.enter = true;
    }
    if (const auto* moved = std::get_if<platform::MouseMoved>(&event)) {
      deps_.mouse.pointerMoved(*moved);
    }
    deps_.touch.minimapTap.handle(event, deps_.ui, deps_.flow.playing() != nullptr, deps_.input);
    if (std::holds_alternative<platform::FocusLost>(event)) {
      state_.focusLost = true;
    }
    if (std::holds_alternative<platform::QuitRequested>(event)) {
      state_.running = false;
      if (deps_.autotest) {
        deps_.autotest->fail("the window was closed");
      }
    }
    const auto* key = std::get_if<platform::KeyChanged>(&event);
    if (key != nullptr && key->down && deps_.shell.debugUi().capturesKeyboard() &&
        !togglesConsole(deps_.input.controls().player(), key->key)) {
      continue;
    }
    const auto* button = std::get_if<platform::MouseButtonChanged>(&event);
    if (button != nullptr && button->down && deps_.shell.debugUi().capturesMouse()) {
      continue;
    }
    if (PlaySession* play = deps_.flow.playing(); play != nullptr && play->mapEvent(event)) {
      continue;
    }
    if (deps_.ui.handleEvent(event)) {
      if (button != nullptr) {
        deps_.mouse.release();
      }
      // The input still knows where the pointer is, for the textboxes' and the naming box's
      // clicks.
      if (const auto* moved = std::get_if<platform::MouseMoved>(&event)) {
        deps_.input.notePointer(*moved);
      }
      continue;
    }
    deps_.input.handle(event);
    if (!deps_.ui.capturesInput() && deps_.flow.playing() != nullptr) {
      deps_.mouse.handle(event, deps_.flow.playing()->scene(),
                         deps_.settings.walkControl().control() == WalkControl::Mouse &&
                             deps_.flow.playing()->pointsAtField());
    }
  }
  return typed;
}

void EventPump::type(const Typed& typed) {
  NewGameInterview* interview = deps_.newGame.interview();
  PlaySession* play = deps_.flow.playing();
  TitleScreen& title = deps_.title;
  // A naming box open takes the keyboard's text as well as its keys.
  const bool deckName = deps_.cardDeck != nullptr && deps_.cardDeck->takesText();
  const bool takesText = deckName || (interview != nullptr && interview->takesText()) ||
                         (play != nullptr && play->takesText()) || deps_.versus.takesText() ||
                         deps_.coop.rooms().takesText() || (play == nullptr && title.takesText());
  state_.typing = takesText;
  // With a real gamepad the naming box keeps its own letters' grid
  // (docs/architecture/controls.md).
  const bool gamepadPlay = deps_.touch.hud.available() && !deps_.touch.hud.visible();
  if (auto switched =
          textInputFocus_.update(deps_.shell.window(), deps_.ui, takesText, gamepadPlay);
      !switched) {
    core::logDebug("game: {}", switched.error().message);
  }
  if (deckName) {
    deps_.cardDeck->type(typed.text, typed.enter);
  } else if (interview != nullptr && interview->takesText()) {
    interview->type(typed.text, typed.enter);
  } else if (play != nullptr && play->takesText()) {
    play->type(typed.text, typed.enter);
  } else if (deps_.versus.takesText()) {
    deps_.versus.screen().type(typed.text, typed.enter);
  } else if (deps_.coop.rooms().takesText()) {
    deps_.coop.rooms().type(typed.text, typed.enter);
  } else if (play == nullptr && title.takesText()) {
    title.type(typed.text, typed.enter);
  }
}

} // namespace dwe::app
