#include <CoreLog.hpp>

#include <algorithm>
#include <cstddef>
#include <limits>
#include <optional>
#include <ranges>
#include <string>
#include <vector>

#include "autotest/steps/Steps.hpp"
#include "field/scene/FieldParts.hpp"

namespace dwe::app {
namespace {

// A click-to-move point must be this far inside the window (a fraction of its smaller side).
constexpr float ClickMargin = 0.02F;
// A new click when the last one was reached (or did not take), and now and then to aim farther
// along the path.
constexpr double RetryClickSeconds = 0.4;
constexpr double RefreshClickSeconds = 3.0;
// The path is sampled this far apart, and a click that did not take skips this many samples more.
constexpr float SampleSpacing = 25.0F;
constexpr int SamplesPerBackoff = 4;
// The farthest point on screen this close to the player, with the path going on beyond it, is
// held instead of clicked.
constexpr float HoldDistance = 80.0F;
constexpr int HoldTicks = 45;

// The window the clicks stay in: its size, and the margin from its edges.
struct ClickArea {
  glm::vec2 size{0.0F};
  float margin = 0.0F;
  std::optional<glm::vec2> menuButton;

  [[nodiscard]] bool takes(glm::vec2 window) const {
    if (window.x < margin || window.y < margin || window.x > size.x - margin ||
        window.y > size.y - margin) {
      return false;
    }
    return !menuButton || glm::distance(window, *menuButton) >= 0.2F * size.y;
  }
};

struct ClickPoint {
  glm::vec2 window{0.0F};
  glm::vec3 world{0.0F};
};

ClickArea clickArea(const AutotestHost& host) {
  const rhi::Extent extent = host.renderer->targetExtent();
  ClickArea area;
  area.size = {static_cast<float>(extent.width), static_cast<float>(extent.height)};
  area.margin = ClickMargin * std::min(area.size.x, area.size.y);
  if (const auto button = host.ui->elementCenter("hud", "menu-button")) {
    area.menuButton = glm::vec2{button->x, button->y};
  }
  return area;
}

// The path sampled between its waypoints, so a walk whose next waypoint is off screen still clicks
// towards it.
std::vector<glm::vec3> pathSamples(glm::vec3 from, const std::vector<glm::vec3>& path) {
  std::vector<glm::vec3> samples;
  for (const glm::vec3& waypoint : path) {
    const float length = groundDistance(from, waypoint);
    const int count = std::max(1, static_cast<int>(length / SampleSpacing));
    for (int index = 1; index <= count; ++index) {
      samples.push_back(from + (waypoint - from) *
                                   (static_cast<float>(index) / static_cast<float>(count)));
    }
    from = waypoint;
  }
  return samples;
}

// The farthest point along the path that is on screen, away from the edges and the HUD's menu
// button, less the samples a backoff skips.
std::optional<ClickPoint> farthestOnScreen(const FieldFeature& scene, const ClickArea& area,
                                           const std::vector<glm::vec3>& samples, int backoff) {
  int skipped = 0;
  for (const glm::vec3& point : std::views::reverse(samples)) {
    const auto window = scene.parts().view.camera.worldToWindow(point);
    if (!window || !area.takes(*window)) {
      continue;
    }
    if (skipped < backoff * SamplesPerBackoff) {
      ++skipped;
      continue;
    }
    return ClickPoint{.window = *window, .world = point};
  }
  return std::nullopt;
}

// Nothing ahead is on screen (the player is at the edge, walking off it): the edge of the window,
// in the direction the path leaves the player.
std::optional<ClickPoint> towardsTheEdge(const FieldFeature& scene, const ClickArea& area,
                                         glm::vec3 position, glm::vec3 ahead) {
  const auto here = scene.parts().view.camera.worldToWindow(position);
  const auto there = scene.parts().view.camera.worldToWindow(ahead);
  if (!here || !there || glm::distance(*here, *there) <= 1.0F) {
    return std::nullopt;
  }
  const glm::vec2 direction = glm::normalize(*there - *here);
  float reachEdge = std::numeric_limits<float>::max();
  for (int axis = 0; axis < 2; ++axis) {
    const float low = area.margin;
    const float high = (axis == 0 ? area.size.x : area.size.y) - area.margin;
    if (direction[axis] > 1e-3F) {
      reachEdge = std::min(reachEdge, (high - (*here)[axis]) / direction[axis]);
    } else if (direction[axis] < -1e-3F) {
      reachEdge = std::min(reachEdge, (low - (*here)[axis]) / direction[axis]);
    }
  }
  return ClickPoint{.window = *here + direction * std::max(reachEdge, 0.0F), .world = position};
}

// Clicks there, or holds the button when the point is next to the player but the path goes on (off
// screen, as an exit at the edge of the screen): a hold walks towards the pointer until released.
void clickOrHold(const StepContext& context, const ClickPoint& chosen, glm::vec3 position,
                 glm::vec3 pathEnd) {
  WalkProgress& walk = context.progress.walk;
  if (groundDistance(position, chosen.world) < HoldDistance &&
      groundDistance(position, pathEnd) > HoldDistance) {
    core::logInfo(
        "autotest: hold at ({:.0f}, {:.0f}) towards ({:.0f}, {:.0f}); player at ({:.0f}, {:.0f})",
        chosen.window.x, chosen.window.y, chosen.world.x, chosen.world.z, position.x, position.z);
    // The hold does not count as progress: a player who does not move under it is still stuck.
    context.controls.holdAt(chosen.window, HoldTicks);
    walk.lastClick = -1.0;
    return;
  }
  core::logInfo(
      "autotest: click at ({:.0f}, {:.0f}) for ({:.0f}, {:.0f}); player at ({:.0f}, {:.0f})",
      chosen.window.x, chosen.window.y, chosen.world.x, chosen.world.z, position.x, position.z);
  context.controls.clickAt(chosen.window);
  walk.lastClick = context.now;
  walk.clickTook = false;
}

// The window point a click step names: a UI element's centre, a window pixel or a ground point.
std::optional<glm::vec2> clickTarget(const StepContext& context, const std::string& text) {
  const std::size_t hash = text.find('#');
  const auto center = hash == std::string::npos
                          ? std::nullopt
                          : context.host.ui->elementCenter(std::string_view{text}.substr(0, hash),
                                                           std::string_view{text}.substr(hash + 1));
  if (!center) {
    return std::nullopt;
  }
  return glm::vec2{center->x, center->y};
}

} // namespace

void walkWithMouse(const StepContext& context) {
  WalkProgress& walk = context.progress.walk;
  const game::field::Field& field = context.host.scene->field();
  const double sinceClick = walk.lastClick < 0.0 ? 1e9 : context.now - walk.lastClick;
  walk.clickTook = walk.clickTook || field.actors().host().hasMoveTarget();
  if (field.actors().host().hasMoveTarget() ? sinceClick < RefreshClickSeconds
                                            : sinceClick < RetryClickSeconds) {
    return;
  }
  // A click that set no target (a point the field cannot reach) is followed by one nearer along the
  // path.
  walk.clickBackoff = walk.lastClick >= 0.0 && !walk.clickTook ? walk.clickBackoff + 1 : 0;
  const ClickArea area = clickArea(context.host);
  const glm::vec3 position = field.actors().host().state().position;
  const std::vector<glm::vec3> samples = pathSamples(position, walk.path);
  std::optional<ClickPoint> chosen =
      farthestOnScreen(*context.host.scene, area, samples, walk.clickBackoff);
  if (!chosen && !samples.empty()) {
    chosen = towardsTheEdge(*context.host.scene, area, position,
                            samples[std::min<std::size_t>(samples.size() - 1, 3)]);
  }
  if (!chosen) {
    walk.clickBackoff = 0;
    return;
  }
  clickOrHold(context, *chosen, position, samples.back());
}

bool runClick(const StepContext& context) {
  const AutotestStep& step = context.step;
  if (context.progress.phase == 1) {
    return true;
  }
  std::optional<glm::vec2> window;
  if (!step.text.empty()) {
    window = clickTarget(context, step.text);
    if (!window) {
      context.fail("no such element");
      return false;
    }
  } else if (step.windowPoint) {
    window = step.point;
  } else {
    const glm::vec2 point = step.point.value_or(glm::vec2{0.0F});
    if (!autotestWalksWithMouse(context.route.start, context.route.device)) {
      // The keys walk the player, so a click would not: the step gives the walk order itself.
      context.walkOrder = glm::vec3{point.x, 0.0F, point.y};
      return true;
    }
    window = context.host.scene->parts().view.camera.worldToWindow({point.x, 0.0F, point.y});
  }
  if (!window) {
    context.fail("the point is not in view");
    return false;
  }
  if (step.kind == AutotestStep::Kind::Hover) {
    context.controls.hover(*window);
  } else {
    context.controls.clickAt(*window);
  }
  context.progress.phase = 1;
  return false;
}

} // namespace dwe::app
