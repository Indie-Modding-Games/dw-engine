#include "chibi/ChibiSkeleton.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <ranges>

namespace dwe::animation::chibi {

using assets::ModelData;

namespace {

// How far the mesh reaches: its lowest and highest height and its widest side.
struct Extent {
  float lowest = Infinity;
  float highest = -Infinity;
  float side = 0.0F;
};

// The joints, their order and the nearest joint above each.
void linkBones(const ModelData& model, Skeleton& skeleton) {
  const assets::ModelSkin& skin = *model.skin;
  skeleton.bones.resize(skin.joints.size());
  std::vector<std::optional<std::uint32_t>> jointOf(model.nodes.size());
  for (std::uint32_t j = 0; j < skin.joints.size(); ++j) {
    jointOf[skin.joints[j]] = j;
    skeleton.bones[j].joint = glm::vec3{glm::inverse(skin.inverseBindMatrices[j])[3]};
  }
  for (const std::uint32_t node : model.nodeOrder) {
    const auto joint = jointOf[node];
    if (!joint) {
      continue;
    }
    skeleton.order.push_back(*joint);
    for (auto up = model.nodes[node].parent; up; up = model.nodes[*up].parent) {
      if (jointOf[*up]) {
        skeleton.bones[*joint].parent = jointOf[*up];
        skeleton.bones[*jointOf[*up]].children.push_back(*joint);
        break;
      }
    }
  }
}

// What each bone's own vertices add up to.
Extent countVertices(const ModelData& model, Skeleton& skeleton) {
  Extent extent;
  for (const assets::ModelPrimitive& primitive : model.primitives) {
    for (const assets::ModelVertex& vertex : primitive.vertices) {
      const std::uint16_t joint = vertex.joints[0];
      if (joint >= skeleton.bones.size()) {
        continue;
      }
      Bone& bone = skeleton.bones[joint];
      ++bone.verts;
      bone.sum += vertex.position;
      if (vertex.position.y < bone.treeLowest.y) {
        bone.treeLowest = vertex.position;
      }
      extent.lowest = std::min(extent.lowest, vertex.position.y);
      extent.highest = std::max(extent.highest, vertex.position.y);
      extent.side = std::max(extent.side, std::abs(vertex.position.x));
      ++skeleton.totalVerts;
    }
  }
  return extent;
}

// Adds each bone's branch up to its parent, the children before the parents.
void sumBranches(Skeleton& skeleton) {
  for (const std::uint32_t joint : std::views::reverse(skeleton.order)) {
    Bone& bone = skeleton.bones[joint];
    bone.treeVerts += bone.verts;
    bone.treeSum += bone.sum;
    bone.treeMeshBones += bone.verts > 0 ? 1 : 0;
    if (bone.parent) {
      Bone& parent = skeleton.bones[*bone.parent];
      parent.treeVerts += bone.treeVerts;
      parent.treeSum += bone.treeSum;
      parent.treeMeshBones += bone.treeMeshBones;
      if (bone.treeLowest.y < parent.treeLowest.y) {
        parent.treeLowest = bone.treeLowest;
      }
    }
  }
}

// Bone 0 is the entity's root and the bones under it the body's (model.c, the object setup); a
// root with a mesh of its own is the body too.
void findBodyRoots(Skeleton& skeleton) {
  for (const std::uint32_t joint : skeleton.order) {
    const Bone& bone = skeleton.bones[joint];
    if (bone.parent) {
      continue;
    }
    if (bone.verts == 0 && !bone.children.empty()) {
      std::ranges::copy(bone.children, std::back_inserter(skeleton.bodyRoots));
    } else {
      skeleton.bodyRoots.push_back(joint);
    }
  }
}

} // namespace

Skeleton readSkeleton(const ModelData& model) {
  Skeleton skeleton;
  linkBones(model, skeleton);
  const Extent extent = countVertices(model, skeleton);
  sumBranches(skeleton);
  if (skeleton.totalVerts > 0) {
    skeleton.ground = extent.lowest;
    skeleton.height = std::max(extent.highest - extent.lowest, 1.0F);
    skeleton.halfWidth = std::max(extent.side, 1.0F);
  }
  findBodyRoots(skeleton);
  return skeleton;
}

glm::vec3 centroid(const Bone& bone) {
  return bone.treeVerts > 0 ? bone.treeSum / static_cast<float>(bone.treeVerts) : bone.joint;
}

std::vector<std::uint32_t> branchOf(const Skeleton& skeleton, std::uint32_t root) {
  std::vector<std::uint32_t> branch{root};
  for (std::size_t i = 0; i < branch.size(); ++i) {
    std::ranges::copy(skeleton.bones[branch[i]].children, std::back_inserter(branch));
  }
  return branch;
}

bool isUnder(const Skeleton& skeleton, std::uint32_t joint, std::uint32_t root) {
  for (std::optional<std::uint32_t> at = joint; at; at = skeleton.bones[*at].parent) {
    if (*at == root) {
      return true;
    }
  }
  return false;
}

std::uint32_t tipOf(const Skeleton& skeleton, std::uint32_t root) {
  std::uint32_t tip = root;
  std::uint32_t at = root;
  for (;;) {
    const auto& children = skeleton.bones[at].children;
    const auto next = std::ranges::max_element(
        children, {}, [&](std::uint32_t child) { return skeleton.bones[child].treeVerts; });
    if (next == children.end() || skeleton.bones[*next].treeVerts == 0) {
      return tip;
    }
    at = *next;
    if (skeleton.bones[at].verts > 0) {
      tip = at;
    }
  }
}

} // namespace dwe::animation::chibi
