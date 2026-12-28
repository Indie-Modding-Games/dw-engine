#include "platform/DeviceMemory.hpp"

#include <PlatformMemory.hpp>

namespace dwe::app {

namespace {

#ifdef __ANDROID__
constexpr bool Handheld = true;
#else
constexpr bool Handheld = false;
#endif

constexpr int EnoughMebibytes = 3300;

} // namespace

DeviceMemory DeviceMemory::current(int pretended) {
  if (pretended > 0) {
    return {.handheld = true, .mebibytes = pretended};
  }
  return {.handheld = Handheld, .mebibytes = platform::systemMebibytes()};
}

bool isShort(const DeviceMemory& memory) {
  return memory.handheld && memory.mebibytes > 0 && memory.mebibytes < EnoughMebibytes;
}

} // namespace dwe::app
