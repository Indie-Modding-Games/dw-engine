#include <dwe/input/touch/ds/ds_format.hpp>

#include <algorithm>

namespace dwe::input::touch {
namespace {

constexpr float MinAngle = 30.0F;
// Measured on a Pixel Fold: the sensor steps by 5°, the DS pose reads 145° and held wide 155°.
constexpr float DsMaxAngle = 147.5F;
constexpr int HeightStep = 16;
constexpr int MinWidth = 1400;
constexpr float HingeShare = 0.045F;
constexpr int MinHingeHeight = 8;

} // namespace

float dsTarget(int width, int height, float angle) {
  if (angle < MinAngle || width < MinWidth || height <= width) {
    return 0.0F;
  }
  return angle <= DsMaxAngle ? 1.0F : 0.0F;
}

DsLayout dsLayout(int width, int height, float progress) {
  DsLayout layout;
  if (progress <= 0.0F || width <= 0 || height <= 0) {
    return layout;
  }
  layout.active = true;
  layout.progress = progress;
  const int hinge =
      std::max(MinHingeHeight, static_cast<int>(static_cast<float>(height) * HingeShare));
  const int dsGame = (height - hinge) / 2;
  const int game =
      std::min(height, static_cast<int>(static_cast<float>(height) +
                                        (static_cast<float>(dsGame - height) * progress)));
  layout.gameHeight = std::min(height, ((game + (HeightStep / 2)) / HeightStep) * HeightStep);
  layout.hingeHeight = static_cast<int>(static_cast<float>(hinge) * progress);
  layout.hingeTop = layout.gameHeight;
  layout.panelTop = layout.hingeTop + layout.hingeHeight;
  layout.panelHeight = std::max(0, height - layout.panelTop);
  return layout;
}

} // namespace dwe::input::touch
