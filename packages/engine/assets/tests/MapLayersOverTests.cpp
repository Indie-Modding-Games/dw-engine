#include <CoreError.hpp>
#include <MapDocument.hpp>
#include <MapImages.hpp>
#include <MapLayerImages.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <filesystem>
#include <format>
#include <string>
#include <string_view>
#include <vector>

#include "LayeredMap.hpp"

using namespace dwe::assets;
using dwe::assets::testing::LayeredMap;
using dwe::assets::testing::layerPicture;

namespace {

constexpr std::string_view OnlyDay = "hours: {day: {picture: day}}\n";
constexpr std::byte Games{1};
constexpr std::byte Arts{2};
constexpr std::byte Storys{3};

// What is seen of a map: whose day, and whether it is drawn as the renewed art is.
struct Seen {
  std::byte day{0};
  bool renewed = false;

  bool operator==(const Seen&) const = default;
};

// A map with the game's layers, those of the renewed art and those of a pack without a style.
struct ThreePacks {
  LayeredMap map{OnlyDay};

  explicit ThreePacks(int storyPriority) {
    map.with("day", 768, 512, Games);
    pack("art", "style: map_art\n", Arts);
    pack("story", std::format("priority: {}\n", storyPriority), Storys);
  }

  void pack(std::string_view id, std::string_view more, std::byte day) {
    map.memory.addFile(std::format("{}/pack.yaml", id),
                       std::format("id: {}\nversion: 1.0.0\nlayer: mods\n{}", id, more));
    map.memory.addFile(std::format("{}/map/m/layers.yaml", id), OnlyDay);
    map.memory.addFile(std::format("{}/map/m/layers/day.png", id), layerPicture(768, 512, day));
  }

  [[nodiscard]] Seen seen(MapArt art, const std::vector<std::filesystem::path>& roots = {
                                          "base", "art", "story"}) const {
    const auto vfs = VirtualFileSystem::mount(map.memory, roots).value();
    const auto layers = loadMapLayers(vfs, loadMapDocument(vfs, "m").value(), art);
    REQUIRE_MESSAGE(layers.has_value(), (layers ? "" : layers.error().message));
    REQUIRE(layers->has_value());
    return {.day = (*layers)->find("day")->pixels[3], .renewed = (*layers)->renewed};
  }
};

} // namespace

TEST_CASE("the layers of a pack over the renewed art win, and those of one under it do not") {
  const ThreePacks over{1};
  CHECK(over.seen(MapArt::Retail) == Seen{.day = Storys, .renewed = true});
  const ThreePacks under{-1};
  CHECK(under.seen(MapArt::Retail) == Seen{.day = Arts, .renewed = true});
}

TEST_CASE("with the original's maps or without the renewed art, the last pack's layers win") {
  for (const int priority : {1, -1}) {
    const ThreePacks packs{priority};
    CHECK(packs.seen(MapArt::Classic) == Seen{.day = Storys});
    CHECK(packs.seen(MapArt::Retail, {"base", "story"}) == Seen{.day = Storys});
  }
}

TEST_CASE("a map that only the renewed art has over the game's stays its own") {
  const ThreePacks packs{1};
  CHECK(packs.seen(MapArt::Retail, {"base", "art"}) == Seen{.day = Arts, .renewed = true});
}
