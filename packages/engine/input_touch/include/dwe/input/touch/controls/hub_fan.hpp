#pragma once

#include <dwe/input/touch/controls/placement.hpp>
#include <dwe/input/touch/controls/touch_action.hpp>

#include <cstdint>

namespace dwe::input::touch {

// The fan of care buttons that the hub opens, and what the last press of the hub and of Back meant
// (apps/docs/modules/engine/input_touch.md, «Touch controls»).
class HubFan {
public:
  [[nodiscard]] bool open() const { return fan_ == Fan::Open; }
  [[nodiscard]] Placement placement(bool careShown, TouchAction action) const;

  // True when the hub is the confirm button this press (and at its release).
  bool pressHub(bool confirms);
  [[nodiscard]] bool releaseHub() const { return hubPress_ == HubPress::Confirm; }
  // True when the press put the fan away instead of being Back (and so is its release).
  bool pressBack(bool careShown);
  bool releaseBack();
  void close() { fan_ = Fan::Closed; }

private:
  enum class Fan : std::uint8_t { Closed, Open };
  enum class HubPress : std::uint8_t { ToggleFan, Confirm };
  enum class BackPress : std::uint8_t { Button, CloseFan };

  Fan fan_ = Fan::Closed;
  HubPress hubPress_ = HubPress::ToggleFan;
  BackPress backPress_ = BackPress::Button;
};

} // namespace dwe::input::touch
