#include "world_map/WorldMapGround.hpp"

#include <WorldChartTiles.hpp>

#include <algorithm>
#include <array>
#include <string>
#include <string_view>

namespace dwe::app {

namespace {

using namespace game::world_chart;

constexpr std::string_view PuffsImage = "world_map/mist";
// What goes with a picture has its name and one of these.
constexpr const char* SeaOf = "_sea";
constexpr const char* CloudsOf = "_clouds";
// Tiles are asked for this part of their size before they come into view.
constexpr float TilesAhead = 0.35F;
// The clouds reach past their picture by this part of it.
constexpr float CloudsBeyond = 1.0F / 32.0F;

Box onScreen(const View& view, const Box& box) {
  return {.min = view.toScreen(box.min), .max = view.toScreen(box.max)};
}

Box screenBox(const View& view) {
  return {.min = glm::vec2{0.0F}, .max = view.frame.screen().size};
}

// The part of a picture a piece of it covers, from 0 to 1.
Box partOf(const Box& piece, const Box& whole) {
  return {.min = (piece.min - whole.min) / whole.size(),
          .max = (piece.max - whole.min) / whole.size()};
}

class Ground {
public:
  Ground(const WorldMapPicture& picture, WorldMapArt& art, WorldMapInk& ink)
      : chart_{*picture.visit.chart}, view_{picture.view}, art_{art}, ink_{ink},
        zoom_{picture.view.scale / picture.view.frame.homeScale()} {}

  void draw() {
    for (const Picture& picture : chart_.pictures) {
      drawPicture(picture);
    }
    for (const Picture& picture : chart_.pictures) {
      drawClouds(picture);
    }
  }

private:
  // A picture that lies within another shows only from close, where the larger one is coarse.
  [[nodiscard]] bool within(const Picture& picture) const {
    return std::ranges::any_of(chart_.pictures, [&](const Picture& other) {
      return other.image != picture.image && other.box.contains(picture.box.min) &&
             other.box.contains(picture.box.max) && other.box.size().x > picture.box.size().x * 2;
    });
  }

  [[nodiscard]] float shown(const Picture& picture) const {
    return within(picture) ? std::clamp((zoom_ - 0.42F) / 0.16F, 0.0F, 1.0F) : 1.0F;
  }

  void drawTiles(const Picture& picture, MapPictureInk ink) {
    for (const Tile& tile : tilesOnScreen(picture, view_, TilesAhead)) {
      if (const auto piece = art_.find(tile.image)) {
        ink.texture = *piece;
        ink.seaPart = partOf(tile.box, picture.box);
        ink_.picture(onScreen(view_, tile.box), ink);
      }
    }
  }

  void drawPicture(const Picture& picture) {
    const float alpha = shown(picture);
    if (alpha <= 0.0F || !picture.box.overlaps(view_.visible())) {
      return;
    }
    MapPictureInk ink{.alpha = alpha, .sea = art_.find(picture.image + SeaOf)};
    if (const auto whole = art_.find(picture.image)) {
      ink.texture = *whole;
      ink_.picture(onScreen(view_, picture.box), ink);
    }
    drawTiles(picture, ink);
  }

  void drawClouds(const Picture& picture) {
    const bool island = within(picture) || chart_.pictures.size() == 1;
    const float alpha = island ? std::clamp(1.25F - (zoom_ * 0.42F), 0.0F, 0.85F) * shown(picture)
                               : std::clamp(1.6F - (zoom_ * 1.9F), 0.0F, 0.9F);
    if (alpha <= 0.0F) {
      return;
    }
    if (const auto clouds = art_.find(picture.image + CloudsOf)) {
      const glm::vec2 beyond = picture.box.size() * CloudsBeyond;
      const Box box{.min = picture.box.min - beyond, .max = picture.box.max + beyond};
      ink_.picture(onScreen(view_, box), {.texture = *clouds, .alpha = alpha, .sea = {}});
    }
  }

  const WorldChart& chart_;
  const View& view_;
  WorldMapArt& art_;
  WorldMapInk& ink_;
  float zoom_;
};

} // namespace

std::vector<std::string> worldMapFirstImages(std::span<const Picture> pictures) {
  std::vector<std::string> images{std::string{PuffsImage}};
  for (const Picture& picture : pictures) {
    images.append_range(std::array{picture.image, picture.image + SeaOf, picture.image + CloudsOf});
  }
  return images;
}

void drawWorldMapSea(const View& view, WorldMapInk& ink) {
  ink.sea(screenBox(view), view.visible());
}

void drawWorldMapGround(const WorldMapPicture& picture, WorldMapArt& art, WorldMapInk& ink) {
  Ground{picture, art, ink}.draw();
}

void drawWorldMapMist(const View& view, const WorldMapMist& mist, WorldMapArt& art,
                      WorldMapInk& ink) {
  const auto puffs = art.find(PuffsImage);
  const auto mask = mist.texture();
  if (puffs && mask) {
    ink.mist(onScreen(view, mist.box()), mist.box(), *mask, *puffs);
  }
}

} // namespace dwe::app
