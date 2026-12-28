#pragma once

#include <AssetId.hpp>
#include <AssetsImage.hpp>
#include <CoreError.hpp>
#include <FileSystem.hpp>
#include <MapImages.hpp>
#include <MapLayerImages.hpp>
#include <VirtualFileSystem.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <string>
#include <string_view>
#include <vector>

#include "map_documents.hpp"

namespace dwe::assets::testing {

// The least a map in layers says.
inline constexpr std::string_view OnlyDay = "hours: {day: {picture: day}}\n";

inline std::vector<std::byte> layerPicture(std::uint32_t width, std::uint32_t height,
                                           std::byte value = std::byte{200}) {
  Image image{.width = width, .height = height, .pixels = {}};
  image.pixels.assign(std::size_t{width} * height * 4, value);
  return encodePng(image).value();
}

// The fixture map is 3 x 2 tiles: 384 x 256 background pixels.
struct LayeredMap {
  MemoryFileSystem memory;

  explicit LayeredMap(std::string_view yaml) {
    memory.addFile("base/pack.yaml", "id: base\nversion: 1.0.0\nlayer: base\n");
    memory.addFile("base/map/m/data.yaml", fixtureMap());
    memory.addFile("base/map/m/layers.yaml", yaml);
  }

  LayeredMap& with(std::string_view name, std::uint32_t width, std::uint32_t height,
                   std::byte value = std::byte{200}) {
    memory.addFile(std::format("base/map/m/layers/{}.png", name),
                   layerPicture(width, height, value));
    return *this;
  }

  VirtualFileSystem mount() {
    const std::vector<std::filesystem::path> roots{"base"};
    return VirtualFileSystem::mount(memory, roots).value();
  }

  std::string failure() {
    const auto vfs = mount();
    const auto layers =
        checkMapLayers(vfs, AssetId::parse("map/m/layers").value(), MapArt::Classic);
    return layers ? "" : layers.error().message;
  }
};

} // namespace dwe::assets::testing
