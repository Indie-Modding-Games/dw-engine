#pragma once

#include <dwe/assets/map_images.hpp>
#include <dwe/core/math.hpp>
#include <dwe/signs/sign_painter.hpp>

#include <vector>

// Sprites cut from the background show its old pixels over a sign; these keep them in step.
namespace dwe::signs::painter {

// How far from where an instance draws a sprite the background holds the sprite's texels: the
// shift (a few pixels each way) with the most equal indices, the nearest on a tie.
glm::ivec2 spriteShift(const assets::IndexedImage& background, const assets::IndexedImage& page,
                       const assets::MapSprite& sprite, const assets::MapObjectInstance& instance);

// The background pixels a sign changed, written into the sprites that show the background there:
// 8-bit sprites in the background's palette (clut -1) whose texel, where an instance places it,
// holds the same index as the background did. Each page touched gets a patch.
void mirrorIntoSprites(const assets::MapImages& images, assets::MapImages& working,
                       const PixelRect& changed, const assets::MapObjects& objects,
                       std::vector<SignPatch>& patches);

} // namespace dwe::signs::painter
