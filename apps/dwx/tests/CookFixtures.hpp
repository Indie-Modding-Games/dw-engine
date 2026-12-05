#pragma once

#include <FileSystem.hpp>
#include <ImagePng.hpp>
#include <TempFolder.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "cook.hpp"
#include "riff_reader.hpp"

// The source pack the dwx cook tests cook and what they read back.
namespace dwe::dwx::testing {

using formats::audio::test::readU32;
using test_support::TempFolder;

inline std::string pngText(std::uint8_t red) {
  formats::image::RgbaImage image{.width = 2, .height = 2, .pixels = {}};
  image.pixels.assign(4, {.r = red, .g = 20, .b = 30, .a = 255});
  const auto png = formats::image::encodePngRgba(image);
  REQUIRE(png.has_value());
  return {reinterpret_cast<const char*>(png->data()), png->size()};
}

// A binary glTF with only its header, which is all the cooker checks.
inline std::string glbText() {
  return std::string{"glTF\x02\x00\x00\x00\x0C\x00\x00\x00", 12};
}

inline void writeSourcePack(const TempFolder& folder) {
  folder.write("src/pack.yaml",
               "id: mod\nversion: 1.0.0\nlayer: mods\ndependencies:\n  - id: base\n"
               "    min_version: 1.0.0\n");
  folder.write("src/map/start/background.png", pngText(10));
  folder.write("src/map/start/collision.yaml", "cells: []\n");
  folder.write("src/digimon/x/model.glb", glbText());
}

inline std::vector<std::byte> readOrEmpty(const std::filesystem::path& file) {
  return assets::DiskFileSystem{}.readFile(file).value_or(std::vector<std::byte>{});
}

inline CookSummary cooked(const TempFolder& folder, std::string_view out = "out") {
  const auto summary = cookPack(cookers(), folder.path() / "src", folder.path() / out);
  REQUIRE(summary.has_value());
  return *summary;
}

} // namespace dwe::dwx::testing
