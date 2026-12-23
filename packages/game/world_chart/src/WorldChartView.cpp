#include <WorldChartView.hpp>

#include <algorithm>

namespace dwe::game::world_chart {

namespace {

// The levels change at these parts of the scale the whole land shows at, and of the home one.
constexpr float IslandFrom = 0.66F;
constexpr float ZoneFrom = 2.0F;

// The margins of the home land, and how far the view goes past the world's edges, in units.
constexpr glm::vec2 HomeMargin{3.0F, 4.0F};
constexpr float EdgeMargin = 4.0F;
// The pictures have some 38 texels per unit: past this many pixels per unit they blur. A screen so
// fine that its zones would not open by then goes a little further.
constexpr float SharpScale = 40.0F;
constexpr float LeastDepth = 3.2F;

// How much of the screen a fitted box takes.
constexpr float FitWidth = 0.72F;
constexpr float FitHeight = 0.66F;
constexpr float FitHeightOverSheet = 0.38F;
// The card's width at the side, and how far it pushes the middle; on a phone it is a sheet below.
constexpr float CardWidth = 520.0F;
constexpr float CardShift = 250.0F;
constexpr float SheetShift = 0.2F;

// On an upright phone the land takes this much of the height and is dragged sideways.
constexpr float UprightHeight = 0.75F;

// The scale the whole land shows at.
float wholeScaleOf(const Box& home, const Screen& screen) {
  const glm::vec2 fit = screen.size / (home.size() + HomeMargin);
  return std::min(fit.x, fit.y);
}

float homeScaleOf(const Box& home, const Screen& screen) {
  const bool upright = screen.compact && screen.size.y > screen.size.x;
  const float tall = screen.size.y * UprightHeight / (home.size().y + HomeMargin.y);
  const float whole = wholeScaleOf(home, screen);
  return upright ? std::max(whole, tall) : whole;
}

} // namespace

Frame::Frame(const Box& world, const Box& home, const Screen& screen)
    : world_{world}, home_{home}, screen_{screen}, homeScale_{homeScaleOf(home, screen)} {}

float Frame::leastScale() const {
  const glm::vec2 fit = screen_.size / world_.size();
  return std::min({fit.x, fit.y, homeScale_});
}

float Frame::mostScale() const {
  return std::max(SharpScale, homeScale_ * LeastDepth);
}

Level Frame::levelAt(float scale) const {
  if (scale < wholeScaleOf(home_, screen_) * IslandFrom) {
    return Level::World;
  }
  return scale < homeScale_ * ZoneFrom ? Level::Island : Level::Zone;
}

// A side that shows whole has the middle still.
Box Frame::limits(float scale) const {
  const glm::vec2 half = screen_.size / (2.0F * scale);
  Box box{.min = world_.min + half - EdgeMargin, .max = world_.max - half + EdgeMargin};
  for (int axis = 0; axis < 2; ++axis) {
    if (box.min[axis] > box.max[axis]) {
      box.min[axis] = box.max[axis] = world_.centre()[axis];
    }
  }
  return box;
}

float Frame::fitScale(const Box& box, bool cardOpen) const {
  const float card = cardOpen && !screen_.compact ? CardWidth * screen_.unit : 0.0F;
  const float height = cardOpen && screen_.compact ? FitHeightOverSheet : FitHeight;
  const glm::vec2 room{(screen_.size.x - card) * FitWidth, screen_.size.y * height};
  const glm::vec2 fit = room / glm::max(box.size(), glm::vec2{0.01F});
  return std::min(fit.x, fit.y);
}

glm::vec2 Frame::cardShift(float scale) const {
  return screen_.compact ? glm::vec2{0.0F, screen_.size.y * SheetShift / scale}
                         : glm::vec2{CardShift * screen_.unit / scale, 0.0F};
}

glm::vec2 View::toScreen(glm::vec2 point) const {
  return ((point - centre) * scale) + (frame.screen().size * 0.5F);
}

glm::vec2 View::toChart(glm::vec2 pixel) const {
  return ((pixel - (frame.screen().size * 0.5F)) / scale) + centre;
}

Box View::visible() const {
  return {.min = toChart(glm::vec2{0.0F}), .max = toChart(frame.screen().size)};
}

} // namespace dwe::game::world_chart
