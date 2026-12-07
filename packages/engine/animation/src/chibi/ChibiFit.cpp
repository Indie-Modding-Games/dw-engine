#include "chibi/ChibiFit.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <map>
#include <optional>
#include <utility>

#include "chibi/ChibiFloor.hpp"
#include "chibi/ChibiMeasure.hpp"
#include "chibi/ChibiRestPose.hpp"
#include "chibi/ChibiShape.hpp"
#include "chibi/ChibiYaml.hpp"

namespace dwe::animation::chibi {

using assets::ModelData;

namespace {

// A ratio's target stops this share inside the end of its range.
constexpr float Inside = 0.01F;
// How many rounds the factors get, and how little they must move to count as settled.
constexpr int FitRounds = 30;
constexpr float Settled = 0.002F;

using Targets = std::array<std::optional<float>, BodyRatioCount>;
// Per factor: the product of the steps asked of it, and how many ratios asked.
using Steps = std::map<float*, std::pair<float, int>>;

// Whether a factor follows the ratio: the ones against the torso. The ones against the height only
// tell whether the model is chibi.
bool drives(BodyRatio ratio) {
  return ratio != BodyRatio::Head && ratio != BodyRatio::Torso;
}

float* factorFor(ChibiProportions& p, BodyRatio ratio) {
  switch (ratio) {
  case BodyRatio::Head:
  case BodyRatio::Torso:
    return nullptr;
  case BodyRatio::HeadSize:
  case BodyRatio::HeadWidth:
    return &p.head;
  case BodyRatio::Arm:
    return &p.arm;
  case BodyRatio::Leg:
    return &p.leg;
  case BodyRatio::Neck:
    return &p.neck;
  case BodyRatio::Tail:
    return &p.tail;
  case BodyRatio::Wing:
    return &p.wing;
  case BodyRatio::Hand:
    return &p.hand;
  case BodyRatio::Foot:
    return &p.foot;
  }
  return nullptr;
}

class Fit {
public:
  Fit(const ModelData& model, const Detected& found, const ChibiOverride* override, ChibiRig& rig,
      RestPose& pose)
      : model_{model}, found_{found}, override_{override}, rig_{rig}, pose_{pose} {}

  // Whether the rig gets factors, after comparing the model's ratios with the profile's.
  [[nodiscard]] bool compare() {
    if (standsOnFeet()) {
      rig_.classification.shape = BodyShape::Unknown;
      return false;
    }
    // The ratios the model and the original's profile both have, against its range; how far out
    // the model is, by its farthest ratio (0 within the range, 1 from twice or half an end of it
    // on).
    bool compared = false;
    for (const BodyRatio ratio : BodyRatios) {
      const auto measured = measuredRatio(ratio);
      if (!measured) {
        continue;
      }
      compared = true;
      if (!measured->range.contains(measured->own)) {
        rig_.outside[measured->index] = true;
        const float end =
            measured->own < measured->range.low ? measured->range.low : measured->range.high;
        outBy_ = std::max(outBy_,
                          std::min(1.0F, std::abs(std::log(measured->own / end)) / std::log(2.0F)));
      }
    }
    rig_.alreadyChibi = compared && std::ranges::none_of(rig_.outside, std::identity{});
    const bool given = override_ != nullptr && !override_->scale.empty();
    if (!compared || (rig_.alreadyChibi && !given)) {
      return false;
    }
    rig_.active = true;
    return true;
  }

  // The factors, a few rounds: each scales its part by how far the drawn ratio is from its target
  // (the torso is the unit: the head, limbs, hands and feet are measured against it, so they do
  // not pull on each other); a head's size and width move the head together. An override's
  // factors stay as given.
  void fit() {
    const Targets targets = ratioTargets();
    giveOverrideFactors();
    for (int round = 0; round < FitRounds; ++round) {
      shapeRig(model_, found_, rig_);
      rig_.drawn = measure(model_, found_.skeleton, rig_.classification, pose_.draw(rig_));
      if (applySteps(stepsToward(targets))) {
        break;
      }
    }
    shapeRig(model_, found_, rig_);
  }

private:
  // Legs shorter than every original's of its shape (past the profile's rounding) are feet under a
  // round body, as the original's fresh and in-training ones stand on: no shape of the profile
  // describes it.
  [[nodiscard]] bool standsOnFeet() const {
    const auto legs = measuredRatio(BodyRatio::Leg);
    return legs && legs->own < legs->range.low && !legs->range.contains(legs->own);
  }

  // A ratio the model and the profile both have.
  struct Measured {
    std::size_t index;
    const ChibiRange& range;
    float own;
  };

  [[nodiscard]] std::optional<Measured> measuredRatio(BodyRatio ratio) const {
    const auto r = static_cast<std::size_t>(ratio);
    const auto& range = rig_.reference.ranges[r];
    const auto own = rig_.measure.ratios[r];
    if (!range || !own || *own <= 0.0F) {
      return std::nullopt;
    }
    return Measured{.index = r, .range = *range, .own = *own};
  }

  // Where each ratio a factor drives goes: into the range (just inside its nearer end), and from
  // there toward the original's middle as far as the model was out, so that one just outside
  // changes only a little and one far outside lands on the original's typical proportions.
  [[nodiscard]] Targets ratioTargets() const {
    Targets target{};
    for (const BodyRatio ratio : BodyRatios) {
      const auto measured = measuredRatio(ratio);
      if (!measured || !drives(ratio)) {
        continue;
      }
      const ChibiRange& range = measured->range;
      const float own = measured->own;
      const float low = std::min(range.low * (1.0F + Inside), range.median);
      const float high = std::max(range.high * (1.0F - Inside), range.median);
      const float start = range.contains(own) ? own : std::clamp(own, low, high);
      target[measured->index] = start * std::pow(range.median / start, outBy_);
    }
    return target;
  }

  void giveOverrideFactors() {
    if (override_ == nullptr) {
      return;
    }
    for (const auto& [name, factor] : override_->scale) {
      if (float* proportion = proportionNamed(rig_.proportions, name)) {
        *proportion = factor;
      }
    }
  }

  [[nodiscard]] bool isFixed(float* factor) const {
    return override_ != nullptr && std::ranges::any_of(override_->scale, [&](const auto& entry) {
             return proportionNamed(rig_.proportions, entry.first) == factor;
           });
  }

  // How far each factor must move to bring the drawn ratios to their targets.
  [[nodiscard]] Steps stepsToward(const Targets& target) {
    Steps steps;
    for (const BodyRatio ratio : BodyRatios) {
      const auto r = static_cast<std::size_t>(ratio);
      const auto now = rig_.drawn.ratios[r];
      float* factor = factorFor(rig_.proportions, ratio);
      if (!target[r] || !now || *now <= 0.0F || factor == nullptr || isFixed(factor)) {
        continue;
      }
      auto& [product, count] = steps[factor];
      product = count == 0 ? *target[r] / *now : product * (*target[r] / *now);
      ++count;
    }
    return steps;
  }

  // Moves every factor by the mean of its steps; true once none moves by more than a little.
  [[nodiscard]] bool applySteps(const Steps& steps) {
    bool settled = true;
    for (const auto& [factor, step] : steps) {
      const float by = std::pow(step.first, 1.0F / static_cast<float>(step.second));
      settled = settled && std::abs(by - 1.0F) < Settled;
      // A chibi has hardly any neck: one never grows; a hand or foot grows at most twice its size
      // (a box of a hand three times as big reads as a glove, not as the original's big hands).
      const float most = factor == &rig_.proportions.neck ? 1.0F
                         : factor == &rig_.proportions.hand || factor == &rig_.proportions.foot
                             ? ChibiMaxExtremity
                             : ChibiMaxFactor;
      *factor = std::clamp(*factor * by, ChibiMinFactor, most);
    }
    return settled;
  }

  const ModelData& model_;
  const Detected& found_;
  const ChibiOverride* override_;
  ChibiRig& rig_;
  RestPose& pose_;
  // How far out of the range the model is, from 0 (within) to 1.
  float outBy_ = 0.0F;
};

// A body along the ground (on four legs, a serpent) reads as big by its length as much as by its
// height; an upright one by its height.
bool liesAlong(BodyShape shape) {
  return shape == BodyShape::Quadruped || shape == BodyShape::Serpent;
}

// The size that draws the reshaped model as big as the model was.
void keepSize(const ModelData& model, const Detected& found, ChibiRig& rig, RestPose& pose) {
  rig.size = 1.0F;
  const BodyMeasure unsized = measure(model, found.skeleton, rig.classification, pose.draw(rig));
  float size = rig.measure.height / unsized.height;
  if (liesAlong(rig.classification.shape)) {
    size = std::sqrt(size * rig.measure.length / unsized.length);
  }
  rig.size = std::clamp(size, ChibiMinFactor, ChibiMaxFactor);
  rig.drawn = measure(model, found.skeleton, rig.classification, pose.draw(rig));
}

} // namespace

void fitChibiRig(const ModelData& model, const Detected& found, const ChibiOverride* override,
                 const ChibiProfile& profile, ChibiRig& rig) {
  RestPose pose{model};
  rig.measure = measure(model, found.skeleton, rig.classification, pose.original());
  rig.drawn = rig.measure;
  const ChibiProfile::Shape* reference = profile.find(rig.classification.shape);
  if (reference == nullptr) {
    return;
  }
  rig.reference = *reference;
  Fit fit{model, found, override, rig, pose};
  if (!fit.compare()) {
    return;
  }
  fit.fit();
  keepSize(model, found, rig, pose);
  settleOnFloor(model, found, rig, pose);
  if (!rig.lift) {
    keepSize(model, found, rig, pose);
  }
}

} // namespace dwe::animation::chibi
