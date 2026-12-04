#include "SpriteMirror.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <span>
#include <utility>

#include "Canvas.hpp"
#include "Patches.hpp"

namespace dwe::signs::painter {

namespace {

// How many pixels a sprite cut from the background may sit off where its instance draws it.
constexpr std::int32_t SpriteShiftReach = 4;

PixelRect spriteRect(const assets::MapSprite& sprite, glm::ivec2 origin) {
  return {.x = origin.x, .y = origin.y, .width = sprite.width, .height = sprite.height};
}

// How many of the sprite's texels equal the background where the instance, moved by `shift`,
// draws them.
std::size_t matches(const assets::IndexedImage& background, const assets::IndexedImage& page,
                    const assets::MapSprite& sprite, const assets::MapObjectInstance& instance,
                    glm::ivec2 shift) {
  const std::int32_t baseX = sprite.texX % assets::MapPageTexels;
  const std::int32_t baseY = sprite.texY % assets::MapPageTexels;
  std::size_t count = 0;
  forEachPixel(spriteRect(sprite, {0, 0}), [&](std::int32_t x, std::int32_t y) {
    const std::int32_t backgroundX = instance.x + shift.x + x;
    const std::int32_t backgroundY = instance.y + shift.y + y;
    if (!inImage(background, backgroundX, backgroundY) || !inImage(page, baseX + x, baseY + y)) {
      return;
    }
    count += indexAt(background, backgroundX, backgroundY) == indexAt(page, baseX + x, baseY + y);
  });
  return count;
}

std::vector<std::int32_t> shownSprites(const assets::MapObjectInstance& instance,
                                       const assets::MapObjects& objects) {
  std::vector<std::int32_t> shown;
  for (const assets::MapSpriteFrame& frame : instance.frames) {
    if (frame.sprite >= 0 && std::cmp_less(frame.sprite, objects.sprites.size()) &&
        !std::ranges::contains(shown, frame.sprite)) {
      shown.push_back(frame.sprite);
    }
  }
  return shown;
}

// The sprite's texels that showed changed background pixels take their new index; returns the
// texels changed.
PixelRect copyChanged(const assets::MapImages& images, const assets::MapImages& working,
                      const PixelRect& changed, const assets::MapSprite& sprite, glm::ivec2 origin,
                      const assets::IndexedImage& source, assets::IndexedImage& page) {
  const std::vector<assets::PaletteColor>& palette = images.backgroundPalettes.front();
  PixelRect touched;
  forEachPixel(intersect(changed, spriteRect(sprite, origin)), [&](std::int32_t x, std::int32_t y) {
    const std::uint8_t before = indexAt(images.background, x, y);
    const std::uint8_t after = indexAt(working.background, x, y);
    const std::int32_t texelX = (sprite.texX % assets::MapPageTexels) + (x - origin.x);
    const std::int32_t texelY = (sprite.texY % assets::MapPageTexels) + (y - origin.y);
    if (before == after || before >= palette.size() || palette[before].alpha == 0 ||
        !inImage(source, texelX, texelY) || indexAt(source, texelX, texelY) != before) {
      return;
    }
    indexAt(page, texelX, texelY) = after;
    touched = unite(touched, {.x = texelX, .y = texelY, .width = 1, .height = 1});
  });
  return touched;
}

void mirrorSprite(const assets::MapImages& images, assets::MapImages& working,
                  const PixelRect& changed, const assets::MapSprite& sprite,
                  const assets::MapObjectInstance& instance, std::vector<SignPatch>& patches) {
  const std::int32_t number = sprite.texX / assets::MapPageTexels;
  assets::MapTexturePage* page = findSignPage(std::span{working.pages}, 8, number);
  const assets::MapTexturePage* source = findSignPage(std::span{images.pages}, 8, number);
  if (page == nullptr || source == nullptr ||
      empty(intersect(changed, spriteRect(sprite, {instance.x, instance.y})))) {
    return;
  }
  // Some sprites were cut a pixel or two off where the instance draws them: the shift at which
  // their texels match the background best says where each texel came from.
  const glm::ivec2 shift = spriteShift(images.background, source->image, sprite, instance);
  const glm::ivec2 origin{instance.x + shift.x, instance.y + shift.y};
  const PixelRect touched =
      copyChanged(images, working, changed, sprite, origin, source->image, page->image);
  if (!empty(touched)) {
    patches.push_back(patchOf(page->image, SignTarget::Kind::Page, 8, number, touched));
  }
}

} // namespace

glm::ivec2 spriteShift(const assets::IndexedImage& background, const assets::IndexedImage& page,
                       const assets::MapSprite& sprite, const assets::MapObjectInstance& instance) {
  glm::ivec2 best{0, 0};
  std::size_t bestCount = 0;
  const PixelRect shifts{.x = -SpriteShiftReach,
                         .y = -SpriteShiftReach,
                         .width = (2 * SpriteShiftReach) + 1,
                         .height = (2 * SpriteShiftReach) + 1};
  forEachPixel(shifts, [&](std::int32_t dx, std::int32_t dy) {
    const std::size_t count = matches(background, page, sprite, instance, {dx, dy});
    const bool closer = std::abs(dx) + std::abs(dy) < std::abs(best.x) + std::abs(best.y);
    if (count > bestCount || (count == bestCount && closer)) {
      bestCount = count;
      best = {dx, dy};
    }
  });
  return best;
}

void mirrorIntoSprites(const assets::MapImages& images, assets::MapImages& working,
                       const PixelRect& changed, const assets::MapObjects& objects,
                       std::vector<SignPatch>& patches) {
  for (const assets::MapObjectInstance& instance : objects.instances) {
    if ((instance.flag & assets::MapObjectInstance::ScreenSpaceFlag) != 0) {
      continue;
    }
    for (const std::int32_t index : shownSprites(instance, objects)) {
      const assets::MapSprite& sprite = objects.sprites[static_cast<std::size_t>(index)];
      if (sprite.clut == -1) {
        mirrorSprite(images, working, changed, sprite, instance, patches);
      }
    }
  }
}

} // namespace dwe::signs::painter
