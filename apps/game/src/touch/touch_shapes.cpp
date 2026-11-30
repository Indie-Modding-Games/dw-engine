#include "touch_shapes.hpp"

#include <dwe/core/math.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <initializer_list>
#include <utility>
#include <vector>

namespace dwe::app::touch {
namespace {

// A signed distance over [-1, 1] x [-1, 1], negative inside.
using Distance = std::function<float(glm::vec2)>;

constexpr int TextureSide = 128;
constexpr float Far = 1.0e9F;

float toSegment(glm::vec2 p, glm::vec2 a, glm::vec2 b) {
  const glm::vec2 pa = p - a;
  const glm::vec2 ba = b - a;
  const float t = std::clamp(glm::dot(pa, ba) / glm::dot(ba, ba), 0.0F, 1.0F);
  return glm::length(pa - ba * t);
}

float stroke(glm::vec2 p, std::initializer_list<glm::vec2> points, float width) {
  float best = Far;
  const glm::vec2* previous = nullptr;
  for (const glm::vec2& point : points) {
    if (previous != nullptr) {
      best = std::min(best, toSegment(p, *previous, point));
    }
    previous = &point;
  }
  return best - width;
}

float roundedBox(glm::vec2 p, float half, float radius) {
  const glm::vec2 q = glm::abs(p) - glm::vec2{half - radius};
  return glm::length(glm::max(q, glm::vec2{0.0F})) + std::min(std::max(q.x, q.y), 0.0F) - radius;
}

float refreshArrow(glm::vec2 p) {
  float best = Far;
  glm::vec2 last{};
  for (int step = 0; step <= 9; ++step) {
    const float angle = glm::radians(40.0F + (30.0F * static_cast<float>(step)));
    const glm::vec2 point{std::cos(angle) * 0.5F, -std::sin(angle) * 0.5F};
    if (step > 0) {
      best = std::min(best, toSegment(p, last, point));
    }
    last = point;
  }
  best = std::min({best, toSegment(p, last, last + glm::vec2{0.3F, 0.02F}),
                   toSegment(p, last, last + glm::vec2{0.02F, -0.3F})});
  return best - 0.09F;
}

core::Result<render::TextureId> makeShape(render::Renderer& renderer, const Distance& distance) {
  std::vector<std::byte> pixels(static_cast<std::size_t>(TextureSide) * TextureSide * 4);
  for (int y = 0; y < TextureSide; ++y) {
    for (int x = 0; x < TextureSide; ++x) {
      const glm::vec2 p{((static_cast<float>(x) + 0.5F) / TextureSide * 2.0F) - 1.0F,
                        ((static_cast<float>(y) + 0.5F) / TextureSide * 2.0F) - 1.0F};
      const float coverage = std::clamp(0.5F - (distance(p) * (TextureSide / 2.0F)), 0.0F, 1.0F);
      const auto alpha = static_cast<std::byte>(std::lround(coverage * 255.0F));
      std::byte* pixel =
          &pixels[((static_cast<std::size_t>(y) * TextureSide) + static_cast<std::size_t>(x)) * 4];
      pixel[0] = pixel[1] = pixel[2] = std::byte{255};
      pixel[3] = alpha;
    }
  }
  return renderer.createTexture({.width = TextureSide, .height = TextureSide}, pixels);
}

} // namespace

core::Result<TouchGlyphs> makeTouchGlyphs(render::Renderer& renderer) {
  TouchGlyphs glyphs{};
  const std::vector<std::pair<render::TextureId*, Distance>> shapes{
      {&glyphs.disc, [](glm::vec2 p) { return glm::length(p) - 0.96F; }},
      {&glyphs.ring, [](glm::vec2 p) { return std::abs(glm::length(p) - 0.9F) - 0.06F; }},
      {&glyphs.letterL,
       [](glm::vec2 p) {
         return stroke(p, {{-0.35F, -0.55F}, {-0.35F, 0.55F}, {0.45F, 0.55F}}, 0.11F);
       }},
      {&glyphs.menu,
       [](glm::vec2 p) {
         return std::min({toSegment(p, {-0.55F, -0.42F}, {0.55F, -0.42F}),
                          toSegment(p, {-0.55F, 0.0F}, {0.55F, 0.0F}),
                          toSegment(p, {-0.55F, 0.42F}, {0.55F, 0.42F})}) -
                0.09F;
       }},
      {&glyphs.back, [](glm::vec2 p) { return std::abs(roundedBox(p, 0.5F, 0.18F)) - 0.09F; }},
      {&glyphs.refresh, refreshArrow},
  };
  for (const auto& [texture, distance] : shapes) {
    auto made = makeShape(renderer, distance);
    if (!made) {
      return std::unexpected{made.error()};
    }
    *texture = *made;
  }
  return glyphs;
}

} // namespace dwe::app::touch
