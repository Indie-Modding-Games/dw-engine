#pragma once

#include <CoreError.hpp>
#include <CoreMath.hpp>
#include <InputState.hpp>
#include <PlatformEvents.hpp>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "autotest/AutotestHost.hpp"
#include "autotest/AutotestRoute.hpp"
#include "autotest/RouteStart.hpp"
#include "field/FieldFeature.hpp"
#include "field/scene/MapShown.hpp"

namespace dwe::app {

// The driver of a route (`dwe-game --autotest <route.yaml>`, apps/docs/guides/vertical-slice.md).
// Keys and mouse events are added to the platform's events, and gamepads are virtual ones of the
// platform, so the input mapping, the UI and the field all run as they do for a player.
class Autotest : public RouteStart {
public:
  // Reads the route; screenshots go to `shots` when given, and are skipped otherwise. Steps of the
  // kinds in `skipKinds` (as written in routes, such as fullscreen) are skipped, and the report
  // says so.
  static core::Result<std::unique_ptr<Autotest>> load(const std::filesystem::path& route,
                                                      std::optional<std::filesystem::path> shots,
                                                      std::vector<std::string> skipKinds);

  Autotest(const Autotest&) = delete;
  Autotest& operator=(const Autotest&) = delete;
  Autotest(Autotest&&) = delete;
  Autotest& operator=(Autotest&&) = delete;
  ~Autotest();

  // Runs the route for one frame, before the platform's events are polled: appends this frame's
  // keyboard and mouse events to `events` and moves the virtual gamepad. `ticks` counts the logic
  // ticks run so far.
  void frame(const AutotestHost& host, std::uint64_t ticks, double now,
             std::vector<platform::Event>& events);
  // Feeds the input the key changes the hold steps ask for at this logic tick, inside the tick
  // loop, so a hold lasts its ticks exactly however long the frames take.
  void feedTick(std::uint64_t tick, input::InputState& input);
  // Notes a map change for the report.
  void mapChanged(const MapChangeTiming& timing);
  // The logic ticks a frame runs, out of the `ticks` its time gives: a walk_to with the keys or
  // the stick steers once a frame, so it caps them. A slow frame (a software renderer draws a few
  // frames a second) would otherwise run its whole quarter second on the last frame's keys, and a
  // run overshoots a turn of the path into a warp cell beside it (mgen02's way back down next to
  // the arrival from below). The game's own ticks are fixed, so this only slows the route's clock.
  [[nodiscard]] int ticksThisFrame(int ticks) const;
  [[nodiscard]] bool finished() const;
  // The ground point of a click step the keys' walk control does not take as a click, once.
  std::optional<glm::vec3> takeWalkOrder();
  // Logs what the run measured (steps, map changes, frame times), while the game is still up.
  void summarize(const AutotestHost& host) const;
  // Judges the run once the game has shut down, so that what teardown reports counts too. Logs the
  // validation layer's state and messages and how many [error] lines the log had, and gives the
  // exit code: 0 when every step passed with no error and no validation message, 2 when it passed
  // but walk_to or wait steps were skipped, 1 otherwise.
  [[nodiscard]] int verdict(std::optional<std::uint64_t> validationMessages) const;
  // Stops the run with a failure, for problems the driver cannot see (the window closed).
  void fail(std::string message);

private:
  struct Run;

  Autotest(AutotestRoute route, std::optional<std::filesystem::path> shots,
           std::vector<std::string> skipKinds);

  std::unique_ptr<Run> run_;
};

} // namespace dwe::app
