#pragma once

#include <SessionStoryProps.hpp>

#include <glm/vec2.hpp>

#include "story/props/LedgeFall.hpp"

namespace dwe::app {

class FieldFeature;

// Draws the fall of the Great Canyon's ledge (LedgeFall) on the map shown: the parts of its
// picture, the map's front that hides what goes under it, the stones and the dust.
class StoryLedgeFall {
public:
  // The scene must outlive this object.
  explicit StoryLedgeFall(FieldFeature& scene);

  void take(const session::LedgeMoves& moves);
  void clear() { fall_.clear(); }
  void advance(double seconds) { fall_.advance(static_cast<float>(seconds)); }
  // Hands the scene this frame's parts, stones and dust.
  void show();
  [[nodiscard]] glm::vec2 shake() const { return fall_.shake(); }

private:
  void showShadows();
  void showParts();
  void showStones();

  FieldFeature* scene_;
  LedgeFall fall_;
  bool stonesShown_ = false;
  bool shadowsBelow_ = false;
};

} // namespace dwe::app
