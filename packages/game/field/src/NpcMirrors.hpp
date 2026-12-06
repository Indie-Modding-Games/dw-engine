#pragma once

#include <NpcRoster.hpp>
#include <NpcValues.hpp>
#include <SceneWorld.hpp>

#include <cstddef>
#include <vector>

namespace dwe::game::field {

// A co-op guest's NPCs show the host's poses instead of walking their own way.
class NpcMirrors {
public:
  // The world and the roster must outlive these.
  NpcMirrors(scene::World& world, NpcRoster& roster) : world_{&world}, roster_{&roster} {}

  [[nodiscard]] std::vector<NpcPose> poses() const;
  // A co-op guest shows the host's pose: path and reactions stop until let go; a script's hold or
  // animation still comes first. False when no NPC is in the pose's slot.
  bool mirror(const NpcPose& pose);
  bool releaseMirror(std::size_t slot);
  void releaseMirrors();
  [[nodiscard]] bool mirrored(std::size_t slot) const;

private:
  scene::World* world_;
  NpcRoster* roster_;
};

} // namespace dwe::game::field
