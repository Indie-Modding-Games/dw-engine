#include <map/MapBillboardQuads.hpp>

#include <cmath>

namespace dwe::render {

namespace {

// A billboard's corners in world space: its middle and its two half sides.
struct BillboardFrame {
  glm::vec3 middle;
  glm::vec3 across;
  glm::vec3 along;
};

// Upright: the camera's right and up, turned on screen. Flat: the world's x and z turned about the
// world's up, the far side first.
BillboardFrame frameOf(const MapBillboard& billboard, const MapCamera& camera) {
  const glm::vec3 right{camera.view()[0][0], camera.view()[1][0], camera.view()[2][0]};
  const glm::vec3 up{camera.view()[0][1], camera.view()[1][1], camera.view()[2][1]};
  const glm::vec2 half = billboard.size * 0.5F;
  const float cosine = std::cos(billboard.turn);
  const float sine = std::sin(billboard.turn);
  const glm::vec3 screenRight = (right * cosine) - (up * sine);
  const glm::vec3 screenUp = (up * cosine) + (right * sine);
  const bool card = !billboard.flat && billboard.card.has_value();
  const glm::vec3 across = billboard.flat ? glm::vec3{cosine, 0.0F, sine} * half.x
                           : card         ? *billboard.card * half.x
                                          : screenRight * half.x;
  const glm::vec3 along = billboard.flat ? glm::vec3{sine, 0.0F, -cosine} * half.y
                          : card         ? glm::vec3{0.0F, half.y, 0.0F}
                                         : screenUp * half.y;
  // The pivot on the centre: the quad's middle moves away from it.
  const glm::vec2 shift =
      billboard.flat || card ? glm::vec2{0.0F} : (glm::vec2{0.5F} - billboard.pivot);
  const glm::vec3 middle = billboard.centre + (screenRight * (shift.x * billboard.size.x)) -
                           (screenUp * (shift.y * billboard.size.y));
  return {.middle = middle, .across = across, .along = along};
}

} // namespace

void addBillboard(MapQuads& quads, const MapBillboards& billboards, const MapBillboard& billboard,
                  const MapCamera& camera) {
  const BillboardTexture* texture = billboards.texture(billboard.texture);
  if (texture == nullptr) {
    return;
  }
  const BillboardFrame frame = frameOf(billboard, camera);
  const glm::mat4 viewProjection = camera.viewProjection();
  const auto clip = [&viewProjection](glm::vec3 world) {
    return viewProjection * glm::vec4{world, 1.0F};
  };
  const auto [middle, across, along] = frame;
  quads.addBlended(
      MapQuad{.corners = {clip(middle - across + along), clip(middle + across + along),
                          clip(middle - across - along), clip(middle + across - along)},
              .uvMin = billboard.texel / texture->size,
              .uvMax = (billboard.texel + billboard.texels) / texture->size,
              .textures = {texture->id.index, NoPalette},
              .color = {billboard.color, 1.0F},
              .sampling = {}},
      billboard.blend);
}

} // namespace dwe::render
