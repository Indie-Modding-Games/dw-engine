#include "DiscMesh.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace dwe::ui {
namespace {

// Segments round a disc: smooth at every size the HUD offers.
constexpr int Segments = 96;
constexpr float FullTurn = 360.0F;

Rml::Vector2f around(float degrees) {
  const float angle = degrees * std::numbers::pi_v<float> / 180.0F;
  return {std::sin(angle), -std::cos(angle)};
}

float angleOf(int segment) {
  return FullTurn * static_cast<float>(segment) / static_cast<float>(Segments);
}

void addVertex(Rml::Mesh& mesh, Rml::Vector2f position, Rml::ColourbPremultiplied colour,
               Rml::Vector2f texture = {0.0F, 0.0F}) {
  mesh.vertices.push_back({.position = position, .colour = colour, .tex_coord = texture});
}

// The triangles of a fan round the vertex `first`, over the ones that follow it.
void closeFan(Rml::Mesh& mesh, int first) {
  for (int segment = 0; segment < Segments; ++segment) {
    mesh.indices.insert(mesh.indices.end(),
                        {first, first + 1 + segment, first + 1 + ((segment + 1) % Segments)});
  }
}

// The four rings of a soft-edged band: its edges and the pixel each one fades out over.
struct SoftBand {
  std::array<float, 4> radii{};
  std::array<bool, 4> clear{true, false, false, true};
};

SoftBand softBand(float radius, float inner, float outer) {
  const float from = std::max(0.0F, radius + inner);
  const float to = std::max(from, radius + outer);
  return {.radii = {std::max(0.0F, from - 1.0F), from, to, to + 1.0F}};
}

void joinRings(Rml::Mesh& mesh, int first, int second) {
  for (int ring = 0; ring < 3; ++ring) {
    const int a = first + ring;
    const int b = second + ring;
    mesh.indices.insert(mesh.indices.end(), {a, a + 1, b + 1, a, b + 1, b});
  }
}

} // namespace

Rml::ColourbPremultiplied premultiplied(unsigned rgba, float opacity) {
  return Rml::Colourb{
      static_cast<Rml::byte>((rgba >> 24U) & 0xFFU), static_cast<Rml::byte>((rgba >> 16U) & 0xFFU),
      static_cast<Rml::byte>((rgba >> 8U) & 0xFFU), static_cast<Rml::byte>(rgba & 0xFFU)}
      .ToPremultiplied(opacity);
}

unsigned rgbaOf(const Rml::Colourb& colour) {
  return (unsigned{colour.red} << 24U) | (unsigned{colour.green} << 16U) |
         (unsigned{colour.blue} << 8U) | unsigned{colour.alpha};
}

unsigned withAlpha(unsigned rgba, unsigned alpha) {
  return (rgba & 0xFFFFFF00U) | (alpha & 0xFFU);
}

std::optional<Disc> discIn(Rml::Element& element, Rml::BoxArea area) {
  const Rml::Vector2f size = element.GetBox().GetSize(area);
  const float radius = std::min(size.x, size.y) / 2.0F;
  if (element.GetRenderManager() == nullptr || radius <= 0.0F) {
    return std::nullopt;
  }
  return Disc{.centre = element.GetBox().GetPosition(area) + (size / 2.0F), .radius = radius};
}

void addDisc(Rml::Mesh& mesh, const Disc& disc, unsigned colour, float opacity) {
  const int first = static_cast<int>(mesh.vertices.size());
  const Rml::ColourbPremultiplied made = premultiplied(colour, opacity);
  addVertex(mesh, disc.centre, made);
  for (int segment = 0; segment < Segments; ++segment) {
    addVertex(mesh, disc.centre + (around(angleOf(segment)) * disc.radius), made);
  }
  closeFan(mesh, first);
}

Rml::Mesh discOfPicture(const Disc& disc, const DiscWindow& window, float opacity) {
  Rml::Mesh mesh;
  const Rml::ColourbPremultiplied white = Rml::Colourb{255, 255, 255, 255}.ToPremultiplied(opacity);
  addVertex(mesh, disc.centre, white, window.centre);
  for (int segment = 0; segment < Segments; ++segment) {
    const Rml::Vector2f way = around(angleOf(segment));
    addVertex(
        mesh, disc.centre + (way * disc.radius), white,
        {window.centre.x + (way.x * window.radius.x), window.centre.y + (way.y * window.radius.y)});
  }
  closeFan(mesh, 0);
  return mesh;
}

void addBand(Rml::Mesh& mesh, const Disc& disc, const DiscBand& band, float opacity) {
  if (band.outer <= band.inner) {
    return;
  }
  const SoftBand rings = softBand(disc.radius, band.inner, band.outer);
  const std::array<unsigned, 4> colours{withAlpha(band.innerColour, 0), band.innerColour,
                                        band.outerColour, withAlpha(band.outerColour, 0)};
  const int first = static_cast<int>(mesh.vertices.size());
  for (int segment = 0; segment < Segments; ++segment) {
    for (std::size_t ring = 0; ring < rings.radii.size(); ++ring) {
      addVertex(mesh, disc.centre + (around(angleOf(segment)) * rings.radii.at(ring)),
                premultiplied(colours.at(ring), opacity));
    }
  }
  for (int segment = 0; segment < Segments; ++segment) {
    joinRings(mesh, first + (4 * segment), first + (4 * ((segment + 1) % Segments)));
  }
}

void addArc(Rml::Mesh& mesh, const Disc& disc, float inner, float outer, const ArcPiece& piece,
            float opacity) {
  if (outer <= inner || piece.to <= piece.from) {
    return;
  }
  const SoftBand rings = softBand(disc.radius, inner, outer);
  const int steps =
      std::max(1, static_cast<int>(std::ceil((piece.to - piece.from) * Segments / FullTurn)));
  const int first = static_cast<int>(mesh.vertices.size());
  for (int step = 0; step <= steps; ++step) {
    const float along = static_cast<float>(step) / static_cast<float>(steps);
    const Rml::Vector2f way = around(std::lerp(piece.from, piece.to, along));
    const auto part = [&](unsigned shift) {
      const float from = static_cast<float>((piece.fromColour >> shift) & 0xFFU);
      const float to = static_cast<float>((piece.toColour >> shift) & 0xFFU);
      return static_cast<unsigned>(std::lround(std::lerp(from, to, along))) << shift;
    };
    const unsigned colour = part(24U) | part(16U) | part(8U) | part(0U);
    for (std::size_t ring = 0; ring < rings.radii.size(); ++ring) {
      addVertex(mesh, disc.centre + (way * rings.radii.at(ring)),
                premultiplied(rings.clear.at(ring) ? withAlpha(colour, 0) : colour, opacity));
    }
  }
  for (int step = 0; step < steps; ++step) {
    joinRings(mesh, first + (4 * step), first + (4 * (step + 1)));
  }
}

} // namespace dwe::ui
