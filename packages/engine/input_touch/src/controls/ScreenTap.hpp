#pragma once

#include <PlatformEvents.hpp>
#include <TouchScene.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace dwe::input::touch {

// The finger on a button the game's own screen shows (TouchScene::screenButtons): it is the
// pointer, whichever finger came first, and never the stick.
class ScreenTap {
public:
  // True when the finger went down on a button. While another finger is on one it does nothing.
  bool press(std::uint64_t finger, glm::vec2 point, std::span<const ScreenButton> buttons,
             float reach);
  // Lifted off the button it pressed, or taken away (no point), it presses nothing.
  void lift(std::optional<glm::vec2> point);
  void cancel() { lift(std::nullopt); }

  [[nodiscard]] bool held() const { return held_.has_value(); }
  [[nodiscard]] bool heldBy(std::uint64_t finger) const { return held_ && held_->finger == finger; }

  // A finger held a control at some point of the frame, which the end of the frame may not show.
  void noteUse(bool holdsFinger) { used_ = used_ || holdsFinger; }
  // Puts its mouse in place of the platform's in a frame in which a finger held a control.
  void claim(std::vector<platform::Event>& events, bool holdsFinger);

private:
  struct Held {
    std::uint64_t finger;
    ScreenButton button;
    float reach;
  };

  void send(glm::vec2 point, bool down);

  std::optional<Held> held_;
  std::vector<platform::Event> events_;
  bool used_ = false;
};

} // namespace dwe::input::touch
