#pragma once

namespace dwe::app {

// What a device says of itself when the game starts.
struct DeviceMemory {
  // A phone or a tablet, whose graphics card has no memory of its own.
  bool handheld = false;
  // Its memory in MiB; 0 when it does not say.
  int mebibytes = 0;

  // This one. `pretended` MiB, over 0, makes it a phone with that much (--phone-memory).
  static DeviceMemory current(int pretended);
};

// Whether the maps' pictures have to take less of it (MapSettings::shortOfMemory): on a handheld
// that says it has 3 GB or less. Those report a little under what they are sold with; one that says
// nothing keeps its pictures whole.
[[nodiscard]] bool isShort(const DeviceMemory& memory);

} // namespace dwe::app
