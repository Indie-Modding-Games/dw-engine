#include <MapFacings.hpp>

#include <cmath>
#include <utility>

namespace dwe::render {

namespace {

constexpr double FullTurn = 360.0;
// Seconds until it no longer moves.
constexpr double TurnTime = 1.9;
// Seconds in view before it turns, past the fade of a map that opens.
constexpr double Notice = 1.0;
// How fast the swing dies down, and how fast it swings.
constexpr double Calm = 2.6;
constexpr double Swing = 4.6;

// From 0 up to 360.
double wrapped(double degrees) {
  const double within = std::fmod(degrees, FullTurn);
  return within < 0.0 ? within + FullTurn : within;
}

} // namespace

double turnedTowards(double from, double to, double seconds) {
  if (seconds >= TurnTime) {
    return wrapped(to);
  }
  const double way = std::remainder(to - from, FullTurn);
  const double left = std::exp(-Calm * seconds) *
                      (std::cos(Swing * seconds) + (Calm / Swing * std::sin(Swing * seconds)));
  return wrapped(from + (way * (1.0 - left)));
}

void MapFacings::show(const std::string& name, double speed) {
  Facing& facing = facings_[name];
  facing.shown = true;
  facing.speed = speed;
  facing.viewed = false;
  facing.inView = 0.0;
}

void MapFacings::hide() {
  for (auto& [name, facing] : facings_) {
    facing.shown = false;
  }
}

bool MapFacings::shown(std::string_view name) const {
  const auto found = facings_.find(name);
  return found != facings_.end() && found->second.shown;
}

void MapFacings::view(std::string_view name, bool seen) {
  if (const auto found = facings_.find(name); found != facings_.end()) {
    found->second.viewed = seen;
  }
}

void MapFacings::update(std::optional<double> seconds) {
  for (auto& [name, facing] : facings_) {
    if (facing.shown) {
      const bool viewed = std::exchange(facing.viewed, false);
      facing.inView = viewed ? facing.inView + seconds.value_or(0.0) : 0.0;
      turn(facing, source_ ? source_(name) : std::nullopt, seconds);
    }
  }
}

void MapFacings::turn(Facing& facing, std::optional<double> target, std::optional<double> seconds) {
  if (!target) {
    facing.degrees = wrapped(facing.degrees + (seconds.value_or(0.0) * facing.speed * FullTurn));
    facing.target.reset();
    facing.seen = true;
    return;
  }
  if (!facing.seen || !seconds) {
    facing.target = target;
    facing.seconds = TurnTime;
    facing.seen = true;
  } else if (facing.target != target && facing.inView >= Notice) {
    facing.target = target;
    facing.from = facing.degrees;
    facing.seconds = 0.0;
  } else {
    facing.seconds += *seconds;
  }
  if (facing.target) {
    facing.degrees = turnedTowards(facing.from, *facing.target, facing.seconds);
  }
}

double MapFacings::turns(std::string_view name) const {
  const auto found = facings_.find(name);
  return found != facings_.end() ? found->second.degrees / FullTurn : 0.0;
}

} // namespace dwe::render
