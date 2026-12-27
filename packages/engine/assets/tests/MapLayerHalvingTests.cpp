#include <AssetId.hpp>
#include <AssetsImage.hpp>
#include <MapDocument.hpp>
#include <MapImages.hpp>
#include <MapLayerImages.hpp>
#include <MapLayers.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <functional>
#include <set>
#include <string>
#include <string_view>

#include "LayeredMap.hpp"

namespace dwe::assets {

using testing::LayeredMap;

TEST_CASE("half the detail halves the fine pictures and the light, and moves nothing") {
  LayeredMap map{"hours: {day: {picture: day}, night: {relight: light}}\n"
                 "cover: {picture: cover, near: 1000, far: 5000}\n"
                 "pieces:\n"
                 "- {picture: fine, box: [0, 0, 20, 10], from: [6, 4], depth: 9}\n"
                 "- {picture: coarse, box: [0, 0, 20, 10], from: [6, 4], scale: 1, depth: 9}\n"
                 "- {picture: odd, box: [0, 0, 9, 9], from: [0, 0], depth: 9}\n"
                 "far: [{picture: sky}]\n"};
  map.with("day", 768, 512).with("light", 192, 128).with("cover", 768, 512);
  map.with("fine", 64, 48).with("coarse", 64, 48).with("odd", 63, 48).with("sky", 1536, 1024);
  const auto vfs = map.mount();
  const auto document = loadMapDocument(vfs, "m").value();
  const auto whole = loadMapLayers(vfs, document, MapArt::Classic).value().value();
  const auto half =
      loadMapLayers(vfs, document, MapArt::Classic, nullptr, LayerDetail::Half).value().value();
  CHECK(whole.halved.empty());
  CHECK(half.halved == std::set<std::string, std::less<>>{"day", "fine", "light", "sky"});
  CHECK(half.find("day")->width == 384);
  CHECK(half.find("day")->height == 256);
  CHECK(half.find("day")->pixels.size() == std::size_t{384} * 256 * 4);
  CHECK(half.find("light")->width == 96);
  for (const std::string_view same : {"cover", "coarse", "odd"}) {
    CAPTURE(same);
    CHECK(half.find(same)->width == whole.find(same)->width);
    CHECK(half.find(same)->pixels == whole.find(same)->pixels);
  }
  // What is placed by the pictures' sides stays where it was.
  CHECK(half.layers == whole.layers);
  CHECK(half.scale == whole.scale);
  for (const auto& [name, image] : whole.pictures) {
    CAPTURE(name);
    CHECK(half.madeSize(name) == whole.madeSize(name));
  }
  CHECK(half.sizeOf(half.layers.far.front()) == whole.sizeOf(whole.layers.far.front()));
}

TEST_CASE("a halved pixel is the mean of the four it was") {
  Image day{.width = 768, .height = 512, .pixels = {}};
  day.pixels.assign(std::size_t{768} * 512 * 4, std::byte{255});
  for (std::size_t channel = 0; channel < 3; ++channel) {
    day.pixels[channel] = std::byte{0};
    day.pixels[4 + channel] = std::byte{100};
    day.pixels[(std::size_t{768} * 4) + channel] = std::byte{100};
    day.pixels[(std::size_t{769} * 4) + channel] = std::byte{200};
  }
  LayeredMap map{"hours: {day: {picture: day}}\n"};
  map.memory.addFile("base/map/m/layers/day.png", encodePng(day).value());
  const auto vfs = map.mount();
  const auto half = loadMapLayers(vfs, loadMapDocument(vfs, "m").value(), MapArt::Classic, nullptr,
                                  LayerDetail::Half)
                        .value()
                        .value();
  const auto& pixels = half.find("day")->pixels;
  CHECK(pixels[0] == std::byte{100});
  CHECK(pixels[3] == std::byte{255});
  CHECK(pixels[4] == std::byte{255});
}

} // namespace dwe::assets
