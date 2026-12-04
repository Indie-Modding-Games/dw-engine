#include <dwe/signs/sign_painter.hpp>

#include <algorithm>
#include <cstddef>
#include <format>
#include <span>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "painter/Canvas.hpp"
#include "painter/Paint.hpp"
#include "painter/Patches.hpp"
#include "painter/SignGeometry.hpp"
#include "painter/SpriteMirror.hpp"
#include "painter/TextLayout.hpp"

namespace dwe::signs {

namespace {

// The image a sign paints into, the same image before any sign, and its palette; or why there is
// none.
struct Target {
  assets::IndexedImage* image = nullptr;
  const assets::IndexedImage* original = nullptr;
  const std::vector<assets::PaletteColor>* palette = nullptr;
  std::string warning{};
};

Target targetOf(const assets::MapImages& images, assets::MapImages& working, const Sign& sign) {
  Target target{.image = &working.background, .original = &images.background};
  if (sign.target.kind == SignTarget::Kind::Page) {
    assets::MapTexturePage* page =
        findSignPage(std::span{working.pages}, sign.target.bitsPerPixel, sign.target.page);
    if (page == nullptr) {
      target.warning = std::format("sign {}: the map has no {}-bit page {}", sign.id,
                                   sign.target.bitsPerPixel, sign.target.page);
      return target;
    }
    target.image = &page->image;
    target.original =
        &findSignPage(std::span{images.pages}, sign.target.bitsPerPixel, sign.target.page)->image;
  }
  target.palette =
      assets::mapClutPalette(sign.target.clut, working.pages, working.backgroundPalettes);
  if (target.palette == nullptr) {
    target.warning = std::format("sign {}: no palette at clut {}", sign.id, sign.target.clut);
  }
  return target;
}

} // namespace

bool SignTextLayout::overflows() const {
  constexpr float Slack = 0.01F;
  return ink.x > room.x + Slack || ink.y > room.y + Slack;
}

bool SignTextLayout::tooSmall() const {
  return size < floorSize - 0.01F;
}

SignTextLayout layOutSignText(const Sign& sign, std::string_view text, const SignFont& font) {
  return painter::layOutInBox(sign, text, font, painter::placeBox(sign).second);
}

std::vector<SignTextLayout> layOutSigns(std::span<const Sign> signs,
                                        const SignResources& resources) {
  std::vector<SignTextLayout> layouts(signs.size());
  std::vector<const SignFont*> fonts(signs.size(), nullptr);
  std::unordered_map<std::string, float> smallest;
  for (std::size_t index = 0; index < signs.size(); ++index) {
    const Sign& sign = signs[index];
    fonts[index] = resources.font ? resources.font(sign.font) : nullptr;
    if (fonts[index] == nullptr) {
      continue;
    }
    const std::string text = resources.text ? resources.text(sign.text) : sign.text;
    layouts[index] = layOutSignText(sign, text, *fonts[index]);
    if (!sign.group.empty() && !layouts[index].lines.empty()) {
      const auto [found, added] = smallest.try_emplace(sign.group, layouts[index].size);
      found->second = std::min(found->second, layouts[index].size);
    }
  }
  for (std::size_t index = 0; index < signs.size(); ++index) {
    const auto found = smallest.find(signs[index].group);
    SignTextLayout& layout = layouts[index];
    if (found == smallest.end() || layout.lines.empty() || layout.size <= found->second) {
      continue;
    }
    layout.size = found->second;
    layout.ink = painter::measure(signs[index], *fonts[index], layout.lines, layout.size).ink;
  }
  return layouts;
}

PixelRect paintSign(assets::IndexedImage& image, std::span<const assets::PaletteColor> palette,
                    const Sign& sign, std::string_view text, const SignFont& font,
                    const assets::IndexedImage* original) {
  return painter::paintLaidOut(image, palette, sign, layOutSignText(sign, text, font), font,
                               original);
}

assets::MapTexturePage* findSignPage(std::span<assets::MapTexturePage> pages,
                                     std::int32_t bitsPerPixel, std::int32_t page) {
  const std::int32_t width = bitsPerPixel == 4 ? assets::MapVramLayout::FourBitPageWidth
                                               : assets::MapVramLayout::EightBitPageWidth;
  const std::int32_t vramX = assets::MapVramLayout::FirstPageX + (page * width);
  const auto found = std::ranges::find_if(pages, [&](const assets::MapTexturePage& candidate) {
    return candidate.bitsPerPixel == bitsPerPixel && candidate.vramX == vramX;
  });
  return found == pages.end() ? nullptr : &*found;
}

const assets::MapTexturePage* findSignPage(std::span<const assets::MapTexturePage> pages,
                                           std::int32_t bitsPerPixel, std::int32_t page) {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-const-cast): the same search, read only.
  return findSignPage(std::span{const_cast<assets::MapTexturePage*>(pages.data()), pages.size()},
                      bitsPerPixel, page);
}

PaintedSigns paintSigns(const assets::MapImages& images, std::span<const Sign> signs,
                        const SignResources& resources, const assets::MapObjects* objects) {
  PaintedSigns painted;
  assets::MapImages working = images;
  const std::vector<SignTextLayout> layouts = layOutSigns(signs, resources);
  for (std::size_t index = 0; index < signs.size(); ++index) {
    const Sign& sign = signs[index];
    const SignFont* font = resources.font ? resources.font(sign.font) : nullptr;
    if (font == nullptr) {
      painted.warnings.push_back(std::format("sign {}: no font {}", sign.id, sign.font));
      continue;
    }
    const Target target = targetOf(images, working, sign);
    if (!target.warning.empty()) {
      painted.warnings.push_back(target.warning);
      continue;
    }
    const PixelRect changed = painter::paintLaidOut(*target.image, *target.palette, sign,
                                                    layouts[index], *font, target.original);
    if (painter::empty(changed)) {
      continue;
    }
    painted.patches.push_back(painter::patchOf(
        *target.image, sign.target.kind, sign.target.bitsPerPixel, sign.target.page, changed));
    if (objects != nullptr && sign.target.kind == SignTarget::Kind::Background &&
        !images.backgroundPalettes.empty()) {
      painter::mirrorIntoSprites(images, working, changed, *objects, painted.patches);
    }
  }
  return painted;
}

void applySignPatches(assets::MapImages& images, std::span<const SignPatch> patches,
                      std::span<const assets::MapSprite> sprites) {
  bool pagesChanged = false;
  for (const SignPatch& patch : patches) {
    assets::IndexedImage* image = &images.background;
    if (patch.kind == SignTarget::Kind::Page) {
      assets::MapTexturePage* page =
          findSignPage(std::span{images.pages}, patch.bitsPerPixel, patch.page);
      if (page == nullptr) {
        continue;
      }
      image = &page->image;
      pagesChanged = true;
    }
    painter::writePatch(*image, patch);
  }
  if (pagesChanged) {
    images.sprites = assets::buildMapSpriteSheet(sprites, images.pages, images.backgroundPalettes);
  }
}

} // namespace dwe::signs
