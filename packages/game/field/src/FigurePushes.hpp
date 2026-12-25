#pragma once

#include <CoreMath.hpp>

#include <cstdint>
#include <optional>
#include <vector>

namespace dwe::game::field {

class Field;

// A figure the player leaned on long enough, and the point of the original's x and z it goes to.
struct FigurePush {
  std::int32_t figure = 0;
  glm::ivec2 point{};

  friend bool operator==(const FigurePush&, const FigurePush&) = default;
};

// The player pushing the map's figures (assets::MapFigure::push): leaning on one asks for its step,
// and whoever decides where the figures stand moves it (in co-op, the host).
class FigurePushes {
public:
  // How long he leans, in frames of the original: half a second.
  static constexpr std::int32_t LeanFrames = 10;

  explicit FigurePushes(Field& field) : field_(&field) {}

  // A map is entered: nothing is being pushed.
  void clear();
  // Frames of the player walking freely toward `heading`, a ground direction or zero.
  void tick(std::int32_t frames, glm::vec2 heading);
  // Asks for a push whoever made it, and for a section of the map's script once it has landed
  // (0 none).
  void ask(const FigurePush& push, std::int32_t section);
  // Whether a figure could end there: it fits, off every cell that leaves the map.
  [[nodiscard]] bool canLand(const FigurePush& push) const;
  // Whether every player who has a way off the map keeps one.
  [[nodiscard]] bool shutsNobodyIn(const FigurePush& push) const;
  // The push asked for since the last call, if any.
  [[nodiscard]] std::optional<FigurePush> takeAsked();

private:
  struct Landing {
    FigurePush push;
    std::int32_t section = 0;
    // Frames the figure has stood elsewhere since it was asked for.
    std::int32_t waited = 0;
  };

  // The step of a figure that heading against it from where the player stands would take.
  [[nodiscard]] std::optional<FigurePush> leanedOn(glm::vec2 heading) const;
  // Whether the step is free all the way, can land and shuts no player in.
  [[nodiscard]] bool isFree(const FigurePush& push) const;
  // Runs the section of a push that has landed, one a tick, and forgets the ones never answered.
  void land(std::int32_t frames);

  Field* field_;
  std::optional<FigurePush> lean_;
  std::int32_t leaned_ = 0;
  std::optional<FigurePush> asked_;
  std::vector<Landing> landing_;
};

} // namespace dwe::game::field
