#pragma once

#include <AssetsImage.hpp>
#include <CoreMath.hpp>

namespace dwe::render {

// The texel of a picture at a place of it, 0 to 1.
[[nodiscard]] glm::vec4 texel(const assets::Image& image, glm::vec2 place);

// A colour of the day in the small light picture of an hour, as relit in map_picture.slang.
[[nodiscard]] glm::vec3 relit(glm::vec3 day, const assets::Image& light, float top,
                              glm::vec2 place);

} // namespace dwe::render
