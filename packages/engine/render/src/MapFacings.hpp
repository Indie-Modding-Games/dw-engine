#pragma once

#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace dwe::render {

// Degrees turned from `from` to `to` after `seconds`, the short way round: it takes about a second
// and a half, goes a little too far and comes back.
double turnedTowards(double from, double to, double seconds);

// The pieces of the maps in layers that face where the story says (assets::MapPiece::faces), by
// name. It stays from one map to the next, so a piece that has another place to face turns to it
// from where it was last seen.
class MapFacings {
public:
  // The degrees a name faces, clockwise from its sheet's first frame; nothing while it has nowhere
  // to look, and it goes round.
  using Source = std::function<std::optional<double>(std::string_view name)>;

  void setSource(Source source) { source_ = std::move(source); }

  // The map shown has a piece of this name, which goes round `speed` times a second when idle.
  void show(const std::string& name, double speed);
  // No map is shown.
  void hide();
  // Whether the map shown has a piece of this name.
  [[nodiscard]] bool shown(std::string_view name) const;

  // Whether the piece of this name is in view in this frame.
  void view(std::string_view name, bool seen);

  // Turns the ones shown, each once it has been in view for a moment, so that it is seen to turn;
  // without `seconds` they are where they should be at once.
  void update(std::optional<double> seconds);
  // Where a name faces now, from 0 to 1 of a turn.
  [[nodiscard]] double turns(std::string_view name) const;

private:
  struct Facing {
    bool shown = false;
    double speed = 0.0;
    double degrees = 0.0;
    // Where it turns to, from where, and since when.
    std::optional<double> target{};
    double from = 0.0;
    double seconds = 0.0;
    bool seen = false;
    // Whether it is in view in this frame, and for how long it has been.
    bool viewed = false;
    double inView = 0.0;
  };

  static void turn(Facing& facing, std::optional<double> target, std::optional<double> seconds);

  Source source_;
  std::map<std::string, Facing, std::less<>> facings_;
};

} // namespace dwe::render
