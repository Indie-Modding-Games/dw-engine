#pragma once

#include <ModelData.hpp>

#include <cstdint>
#include <limits>
#include <optional>
#include <vector>

namespace dwe::animation::chibi {

inline constexpr float Infinity = std::numeric_limits<float>::infinity();

struct Bone {
  std::optional<std::uint32_t> parent;
  std::vector<std::uint32_t> children;
  glm::vec3 joint{0.0F};
  std::uint32_t verts = 0;
  glm::vec3 sum{0.0F};
  // The whole branch from this bone down.
  std::uint32_t treeVerts = 0;
  std::uint32_t treeMeshBones = 0;
  glm::vec3 treeSum{0.0F};
  glm::vec3 treeLowest{0.0F, Infinity, 0.0F};
};

struct Skeleton {
  std::vector<Bone> bones;
  // Parents before children.
  std::vector<std::uint32_t> order;
  std::vector<std::uint32_t> bodyRoots;
  std::uint32_t totalVerts = 0;
  float ground = 0.0F;
  float height = 1.0F;
  float halfWidth = 1.0F;
};

// The bones of a skinned model with what the mesh gives each (and each branch), in the rest pose.
[[nodiscard]] Skeleton readSkeleton(const assets::ModelData& model);

[[nodiscard]] glm::vec3 centroid(const Bone& bone);
// Every joint of the branch from `root` down (root first).
[[nodiscard]] std::vector<std::uint32_t> branchOf(const Skeleton& skeleton, std::uint32_t root);
[[nodiscard]] bool isUnder(const Skeleton& skeleton, std::uint32_t joint, std::uint32_t root);
// The end of a branch: down its biggest child, bone after bone, to the last one with a mesh.
[[nodiscard]] std::uint32_t tipOf(const Skeleton& skeleton, std::uint32_t root);

} // namespace dwe::animation::chibi
