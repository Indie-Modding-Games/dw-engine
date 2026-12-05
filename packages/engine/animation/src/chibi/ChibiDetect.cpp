#include "chibi/ChibiDetect.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <ranges>
#include <utility>

namespace dwe::animation::chibi {

using assets::ModelData;

namespace {

// A branch counts as a limb (for where the trunk ends) with this share of the vertices.
constexpr float LimbShare = 0.04F;
// A head has at least this share of the vertices.
constexpr float HeadShare = 0.05F;
// Within this share of the half width a branch is in the middle of the body.
constexpr float MiddleShare = 0.25F;
// A leg's centroid is below where it hangs by this share of how far down it reaches.
constexpr float LegDrop = 0.35F;
// A leg goes down more than this times sideways (to the joint at its end).
constexpr float LegSlope = 0.8F;
// A leg hangs from the lower part of the body: at most this share of the height above the ground.
constexpr float LegAttach = 0.6F;
// An arm hangs: its centroid is this share of the height below where it hangs; a wing does not.
constexpr float ArmDrop = 0.1F;
// A wing that goes back: its centroid is this share of the height behind where it hangs.
constexpr float WingBack = 0.15F;

// What each branch of the trunk is: a leg, the head, or an arm, wing, tail or other appendage.
class BranchSorter {
public:
  BranchSorter(const Skeleton& skeleton, float total, glm::vec3 trunkCentre)
      : skeleton_{skeleton}, total_{total}, trunkCentre_{trunkCentre} {}

  void sort(std::vector<Branch>& branches) const {
    markLegs(branches);
    classifyBranches(branches, findHead(branches));
  }

private:
  // A leg reaches the ground, hangs from the lower part of the body and goes down more than
  // sideways.
  [[nodiscard]] bool isLeg(const Branch& branch) const {
    const Bone& bone = skeleton_.bones[branch.root];
    const glm::vec3 attach = bone.joint;
    const glm::vec3 centre = centroid(bone);
    const glm::vec3 low = bone.treeLowest;
    const glm::vec3 tip = skeleton_.bones[tipOf(skeleton_, branch.root)].joint;
    const float down = attach.y - low.y;
    const float sideways = glm::length(glm::vec2{tip.x - attach.x, tip.z - attach.z});
    return bone.treeMeshBones >= 2 && low.y <= skeleton_.ground + GroundShare * skeleton_.height &&
           attach.y <= skeleton_.ground + LegAttach * skeleton_.height &&
           down >= LegSlope * sideways && attach.y - centre.y >= LegDrop * down;
  }

  void markLegs(std::vector<Branch>& branches) const {
    for (Branch& branch : branches) {
      if (isLeg(branch)) {
        branch.part = BodyPart::Leg;
      }
    }
  }

  // The head: the branch in the middle, highest and most forward of the trunk.
  [[nodiscard]] std::optional<std::size_t> findHead(const std::vector<Branch>& branches) const {
    std::optional<std::size_t> headBranch;
    float best = 0.0F;
    for (std::size_t b = 0; b < branches.size(); ++b) {
      const Branch& branch = branches[b];
      const Bone& bone = skeleton_.bones[branch.root];
      const glm::vec3 centre = centroid(bone);
      if (branch.part != BodyPart::None ||
          static_cast<float>(bone.treeVerts) < HeadShare * total_ ||
          std::abs(centre.x) > MiddleShare * skeleton_.halfWidth) {
        continue;
      }
      const float score =
          ((centre.y - trunkCentre_.y) + (centre.z - trunkCentre_.z)) / skeleton_.height;
      if (score > best) {
        best = score;
        headBranch = b;
      }
    }
    return headBranch;
  }

  // An arm hangs to a side, a wing does not or goes back, a tail is in the middle behind; a branch
  // of one bone is left as is.
  [[nodiscard]] BodyPart appendageOf(const Branch& branch) const {
    const Bone& bone = skeleton_.bones[branch.root];
    if (bone.treeMeshBones < 2) {
      return BodyPart::Other;
    }
    const glm::vec3 attach = bone.joint;
    const glm::vec3 centre = centroid(bone);
    if (std::abs(centre.x) > MiddleShare * skeleton_.halfWidth) {
      const bool hangs = centre.y < attach.y - ArmDrop * skeleton_.height;
      const bool back = centre.z < attach.z - WingBack * skeleton_.height;
      return hangs && !back ? BodyPart::Arm : BodyPart::Wing;
    }
    return centre.z < trunkCentre_.z ? BodyPart::Tail : BodyPart::Other;
  }

  void classifyBranches(std::vector<Branch>& branches,
                        std::optional<std::size_t> headBranch) const {
    for (std::size_t b = 0; b < branches.size(); ++b) {
      Branch& branch = branches[b];
      if (b == headBranch) {
        branch.part = BodyPart::Head;
      } else if (branch.part == BodyPart::None) {
        branch.part = appendageOf(branch);
      }
    }
  }

  const Skeleton& skeleton_;
  float total_;
  glm::vec3 trunkCentre_;
};

class Detector {
public:
  Detector(const ModelData& model, const ChibiOverride* override)
      : override_{override}, skeleton_{found_.skeleton} {
    found_.skeleton = readSkeleton(model);
    const std::size_t count = skeleton_.bones.size();
    found_.classification.parts.assign(count, BodyPart::None);
    found_.trunk.assign(count, false);
    total_ = static_cast<float>(skeleton_.totalVerts);
  }

  Detected run() {
    if (skeleton_.totalVerts == 0) {
      return std::move(found_);
    }
    markTrunk();
    collectBranches();
    BranchSorter{skeleton_, total_, trunkCentre_}.sort(found_.branches);
    overrideParts();
    overrideHead();
    assignParts();
    markNeck();
    pickShape();
    return std::move(found_);
  }

private:
  [[nodiscard]] bool isLimb(std::uint32_t joint) const {
    const Bone& bone = skeleton_.bones[joint];
    return bone.treeMeshBones >= 2 && static_cast<float>(bone.treeVerts) >= LimbShare * total_;
  }

  // Where two limbs part, and every bone with such a place under it.
  [[nodiscard]] std::vector<bool> partingPlaces() const {
    std::vector<bool> parting(skeleton_.bones.size(), false);
    for (const std::uint32_t joint : std::views::reverse(skeleton_.order)) {
      const Bone& bone = skeleton_.bones[joint];
      const auto limbs =
          std::ranges::count_if(bone.children, [&](std::uint32_t child) { return isLimb(child); });
      parting[joint] = parting[joint] || limbs >= 2;
      if (bone.parent && parting[joint]) {
        parting[*bone.parent] = true;
      }
    }
    return parting;
  }

  // The trunk is the body's roots and the bones under them down to the last place where two limbs
  // part.
  void markTrunk() {
    const std::vector<bool> parting = partingPlaces();
    for (const std::uint32_t joint : skeleton_.order) {
      const Bone& bone = skeleton_.bones[joint];
      const bool bodyRoot = std::ranges::contains(skeleton_.bodyRoots, joint);
      if (bodyRoot || (bone.parent && found_.trunk[*bone.parent] && parting[joint])) {
        found_.trunk[joint] = true;
        found_.classification.parts[joint] = BodyPart::Trunk;
      }
    }
  }

  // The branches that hang from the trunk, and the middle of the trunk's own vertices.
  void collectBranches() {
    glm::vec3 trunkSum{0.0F};
    std::uint32_t trunkVerts = 0;
    for (std::uint32_t joint = 0; joint < skeleton_.bones.size(); ++joint) {
      if (!found_.trunk[joint]) {
        continue;
      }
      trunkSum += skeleton_.bones[joint].sum;
      trunkVerts += skeleton_.bones[joint].verts;
      for (const std::uint32_t child : skeleton_.bones[joint].children) {
        if (!found_.trunk[child] && skeleton_.bones[child].treeVerts > 0) {
          found_.branches.push_back({.root = child});
        }
      }
    }
    trunkCentre_ = trunkVerts > 0 ? trunkSum / static_cast<float>(trunkVerts)
                   : skeleton_.bodyRoots.empty()
                       ? glm::vec3{0.0F}
                       : skeleton_.bones[skeleton_.bodyRoots.front()].joint;
  }

  void overrideParts() {
    if (override_ == nullptr) {
      return;
    }
    for (Branch& branch : found_.branches) {
      if (const auto part = override_->parts.find(branch.root); part != override_->parts.end()) {
        branch.part = part->second;
      }
    }
  }

  // The head bone: the override's, or later the one with the most vertices of the head's branch.
  void overrideHead() {
    ChibiClassification& out = found_.classification;
    if (override_ == nullptr || !override_->head || *override_->head >= skeleton_.bones.size()) {
      return;
    }
    out.head = *override_->head;
    for (Branch& branch : found_.branches) {
      if (branch.part == BodyPart::Head && !isUnder(skeleton_, *out.head, branch.root)) {
        branch.part = BodyPart::Other;
      }
      if (isUnder(skeleton_, *out.head, branch.root)) {
        branch.part = BodyPart::Head;
      }
    }
  }

  void countPart(BodyPart part) {
    ChibiClassification& out = found_.classification;
    switch (part) {
    case BodyPart::Leg:
      ++out.legs;
      break;
    case BodyPart::Arm:
      ++out.arms;
      break;
    case BodyPart::Wing:
      ++out.wings;
      break;
    case BodyPart::Tail:
      ++out.tails;
      break;
    default:
      break;
    }
  }

  // Gives every bone of a branch its part, and counts the branches of each kind.
  void assignParts() {
    ChibiClassification& out = found_.classification;
    for (const Branch& branch : found_.branches) {
      const std::vector<std::uint32_t> joints = branchOf(skeleton_, branch.root);
      if (branch.part == BodyPart::Head && !out.head) {
        out.head = *std::ranges::max_element(
            joints, {}, [&](std::uint32_t joint) { return skeleton_.bones[joint].verts; });
      }
      for (const std::uint32_t joint : joints) {
        out.parts[joint] = branch.part;
      }
      countPart(branch.part);
    }
  }

  // The head's branch: its bones are other, the head carries what hangs from it and the bones
  // between the trunk and the head are its neck.
  void markHeadBranch(const Branch& branch) {
    ChibiClassification& out = found_.classification;
    for (const std::uint32_t joint : branchOf(skeleton_, branch.root)) {
      out.parts[joint] = BodyPart::Other;
    }
    for (const std::uint32_t joint : branchOf(skeleton_, *out.head)) {
      out.parts[joint] = BodyPart::Head;
    }
    if (branch.root == *out.head) {
      return;
    }
    for (auto up = skeleton_.bones[*out.head].parent; up; up = skeleton_.bones[*up].parent) {
      out.parts[*up] = BodyPart::Neck;
      if (*up == branch.root) {
        break;
      }
    }
  }

  void markNeck() {
    const ChibiClassification& out = found_.classification;
    if (!out.head) {
      return;
    }
    for (const Branch& branch : found_.branches) {
      if (isUnder(skeleton_, *out.head, branch.root)) {
        markHeadBranch(branch);
      }
    }
  }

  // Four legs make a quadruped, none with a long tail a serpent, wings and no arms a winged body,
  // and two legs or two arms a biped.
  void pickShape() {
    ChibiClassification& out = found_.classification;
    if (out.legs >= 4) {
      out.shape = BodyShape::Quadruped;
    } else if (out.legs == 0 && out.tails > 0) {
      out.shape = BodyShape::Serpent;
    } else if (out.wings >= 2 && out.arms == 0) {
      out.shape = BodyShape::Winged;
    } else if (out.legs >= 2 || out.arms >= 2) {
      out.shape = BodyShape::Biped;
    }
    if (override_ != nullptr && override_->shape) {
      out.shape = *override_->shape;
    }
  }

  const ChibiOverride* override_;
  Detected found_;
  const Skeleton& skeleton_;
  float total_ = 0.0F;
  glm::vec3 trunkCentre_{0.0F};
};

} // namespace

Detected detect(const ModelData& model, const ChibiOverride* override) {
  return Detector{model, override}.run();
}

} // namespace dwe::animation::chibi
