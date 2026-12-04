#pragma once

#include <glm/glm.hpp>

#include <cstdint>
#include <vector>

#include "scene_prims.hpp"

namespace dwe::app {

// The iris of a lost life and of a death (murd.c: MURD_renderIris, dooa.c: DOOA_renderIrisWindow):
// its size on this frame of a close from `start` to `end`, 200 down to 0 in 4.12 of the glow
// image's scale; frames past the end count as the end.
[[nodiscard]] std::int32_t irisRadius(std::int32_t start, std::int32_t end, std::int32_t frame);

// MURD_isDigimonLargerThanIris: whether the iris is no larger than the partner's box (getDistance
// of twice its radius, its height and twice its radius) seen at `partnerPixels` original pixels;
// from then on the partner is drawn over it.
[[nodiscard]] bool irisWithinPartner(std::int32_t radius, float partnerPixels);

// The iris around a clip point: the glow image's ring (SPOT256's top left quarter, mirrored into
// four) and four rectangles of its white texel to the screen's edges, subtracted from the picture,
// so that only a hole of the radius stays.
[[nodiscard]] std::vector<ScenePrim> irisPrims(glm::vec4 centre, std::int32_t radius,
                                               rhi::TextureId spot);

} // namespace dwe::app
