#include <AnimationChibi.hpp>

#include <algorithm>

namespace dwe::animation {

std::string_view nameOf(BodyShape shape) {
  switch (shape) {
  case BodyShape::Biped:
    return "biped";
  case BodyShape::Quadruped:
    return "quadruped";
  case BodyShape::Winged:
    return "winged";
  case BodyShape::Serpent:
    return "serpent";
  case BodyShape::Unknown:
    break;
  }
  return "unknown";
}

std::string_view nameOf(BodyPart part) {
  switch (part) {
  case BodyPart::Trunk:
    return "trunk";
  case BodyPart::Neck:
    return "neck";
  case BodyPart::Head:
    return "head";
  case BodyPart::Arm:
    return "arm";
  case BodyPart::Leg:
    return "leg";
  case BodyPart::Tail:
    return "tail";
  case BodyPart::Wing:
    return "wing";
  case BodyPart::Other:
    return "other";
  case BodyPart::None:
    break;
  }
  return "none";
}

std::string_view nameOf(BodyRatio ratio) {
  switch (ratio) {
  case BodyRatio::Head:
    return "head";
  case BodyRatio::HeadSize:
    return "head_size";
  case BodyRatio::HeadWidth:
    return "head_width";
  case BodyRatio::Torso:
    return "torso";
  case BodyRatio::Arm:
    return "arm";
  case BodyRatio::Leg:
    return "leg";
  case BodyRatio::Neck:
    return "neck";
  case BodyRatio::Tail:
    return "tail";
  case BodyRatio::Wing:
    return "wing";
  case BodyRatio::Hand:
    return "hand";
  case BodyRatio::Foot:
    return "foot";
  }
  return "head";
}

std::optional<BodyShape> bodyShapeNamed(std::string_view name) {
  for (const BodyShape shape : {BodyShape::Unknown, BodyShape::Biped, BodyShape::Quadruped,
                                BodyShape::Winged, BodyShape::Serpent}) {
    if (nameOf(shape) == name) {
      return shape;
    }
  }
  return std::nullopt;
}

std::optional<BodyPart> bodyPartNamed(std::string_view name) {
  for (const BodyPart part : {BodyPart::Neck, BodyPart::Head, BodyPart::Arm, BodyPart::Leg,
                              BodyPart::Tail, BodyPart::Wing, BodyPart::Other}) {
    if (nameOf(part) == name) {
      return part;
    }
  }
  return std::nullopt;
}

std::optional<BodyRatio> bodyRatioNamed(std::string_view name) {
  const auto found = std::ranges::find(BodyRatios, name, [](BodyRatio r) { return nameOf(r); });
  return found == BodyRatios.end() ? std::nullopt : std::optional{*found};
}

} // namespace dwe::animation
