#pragma once

#include <dwe/game/curling/curling.hpp>
#include <dwe/session/curling_adapter.hpp>

#include <cstdint>

namespace dwe::app {

class FieldFeature;

// What the match shows on the field: the camera it moves, the characters it animates and turns,
// the lit rings, the stones and the aim arrow, and where the hands hold a stone.
class CurlingStage {
public:
  // The adapter must outlive this object.
  explicit CurlingStage(session::CurlingAdapter& curling) : curling_{&curling} {}

  void begin(FieldFeature& scene);
  // The match's Camera, Scroll, Follow and Animation events; the others are not the stage's.
  void apply(FieldFeature& scene, const game::curling::CurlingEvent& event);
  // KAR_renderScene places the stone in a hand where the hand is drawn: the match throws it from
  // there.
  void placeHands(FieldFeature& scene);
  // The facing the match gave each character (rotation.vy), at once.
  void faceCharacters(FieldFeature& scene) const;
  void show(FieldFeature& scene);
  void end(FieldFeature& scene);

private:
  void scroll(FieldFeature& scene, std::int32_t dx, std::int32_t dy);
  void showRings(FieldFeature& scene, std::uint32_t lit);
  void animate(FieldFeature& scene, std::int32_t who, std::int32_t animation);

  session::CurlingAdapter* curling_;
  // The rings whose map objects show now (Match::litRings); none known before the first frame.
  static constexpr std::uint32_t UnknownRings = ~0U;
  std::uint32_t shownRings_ = UnknownRings;
};

} // namespace dwe::app
