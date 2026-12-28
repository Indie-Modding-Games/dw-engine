#pragma once

#include <PlatformEvents.hpp>
#include <TouchScene.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "controls/HubFan.hpp"
#include "controls/IdleFade.hpp"
#include "controls/ScreenTap.hpp"
#include "controls/TouchControl.hpp"

namespace dwe::input::touch {

// Which control each finger holds, and the pad events, fan commands and buzzes its presses give.
class TouchPresses {
public:
  using Haptic = std::function<void()>;

  // What a press reads and changes: the controls on screen and what the game shows.
  struct Scene {
    std::vector<Control>& controls;
    const TouchScene& game;
    bool inPanel;
  };

  explicit TouchPresses(Haptic haptic) : haptic_(std::move(haptic)) {}

  void hold(std::uint64_t finger, std::size_t control) { fingers_[finger] = control; }
  void lift(std::uint64_t finger) { fingers_.erase(finger); }
  void liftAll() {
    fingers_.clear();
    tap_.cancel();
  }
  [[nodiscard]] bool holdsFinger() const { return !fingers_.empty() || tap_.held(); }

  // Presses the controls a finger holds and releases the others.
  void refresh(const Scene& scene, std::vector<platform::Event>& out);
  void buzz() const;

  // The finger on a button of the game's own screen, instead of on a control.
  [[nodiscard]] ScreenTap& tap() { return tap_; }
  [[nodiscard]] HubFan& fan() { return fan_; }
  [[nodiscard]] const HubFan& fan() const { return fan_; }
  [[nodiscard]] IdleFade& fade() { return fade_; }
  [[nodiscard]] std::vector<std::string> takeCommands() { return std::exchange(commands_, {}); }

private:
  void setPressed(Control& control, bool down, const Scene& scene,
                  std::vector<platform::Event>& out);
  void pressHub(bool down, const Scene& scene, std::vector<platform::Event>& out);

  Haptic haptic_;
  std::unordered_map<std::uint64_t, std::size_t> fingers_;
  std::vector<std::string> commands_;
  ScreenTap tap_;
  HubFan fan_;
  IdleFade fade_;
};

} // namespace dwe::input::touch
