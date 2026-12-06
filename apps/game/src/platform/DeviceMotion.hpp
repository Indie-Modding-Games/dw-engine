#pragma once

namespace dwe::app {

class PlaySession;

// Shaking the phone charges the battle's finisher, as mashing L1/R1 does (the battle_charge
// command).
class DeviceMotion {
public:
  DeviceMotion();

  void update(PlaySession* play);

private:
  static constexpr int MaxShakesPerFrame = 4;

  int lastShakes_;
};

} // namespace dwe::app
