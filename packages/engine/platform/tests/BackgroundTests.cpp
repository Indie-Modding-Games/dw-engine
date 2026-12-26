#include <BackgroundWatch.hpp>
#include <Platform.hpp>

#include <SDL3/SDL_hints.h>
#include <doctest/doctest.h>

namespace dwe::platform {

TEST_CASE("the background handler runs at once, without waiting for the events to be polled") {
  SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
  const auto platform = Platform::create();
  REQUIRE(platform.has_value());
  int told = 0;
  {
    const BackgroundWatch watch{[&told] { ++told; }};
    BackgroundWatch::sendToBackground();
    CHECK(told == 1);
  }
  BackgroundWatch::sendToBackground();
  CHECK(told == 1);
}

} // namespace dwe::platform
