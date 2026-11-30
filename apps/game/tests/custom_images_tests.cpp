// The player's own images on the phone (custom_images.hpp): which names are images of the game,
// the PNG header and the choice of using the pack.

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>

#include "custom_images.hpp"

namespace dwe::app {
namespace {

std::array<std::byte, 24> pngHeader(std::uint32_t width, std::uint32_t height) {
  const std::array<unsigned char, 24> bytes{0x89,
                                            'P',
                                            'N',
                                            'G',
                                            0x0D,
                                            0x0A,
                                            0x1A,
                                            0x0A,
                                            0,
                                            0,
                                            0,
                                            13,
                                            'I',
                                            'H',
                                            'D',
                                            'R',
                                            static_cast<unsigned char>(width >> 24U),
                                            static_cast<unsigned char>(width >> 16U),
                                            static_cast<unsigned char>(width >> 8U),
                                            static_cast<unsigned char>(width),
                                            static_cast<unsigned char>(height >> 24U),
                                            static_cast<unsigned char>(height >> 16U),
                                            static_cast<unsigned char>(height >> 8U),
                                            static_cast<unsigned char>(height)};
  std::array<std::byte, 24> out{};
  for (std::size_t i = 0; i < out.size(); ++i) {
    out.at(i) = static_cast<std::byte>(bytes.at(i));
  }
  return out;
}

} // namespace

TEST_CASE("an image's name is read from the first map or texture folder, in lowercase") {
  CHECK(imageTarget("map/mayo01/background_day.png") ==
        std::optional<std::string>{"map/mayo01/background_day.png"});
  CHECK(imageTarget("dwe-images/Map/MAYO01/Background_Night.PNG") ==
        std::optional<std::string>{"map/mayo01/background_night.png"});
  CHECK(imageTarget("export\\texture\\etcna\\title2_palette0.png") ==
        std::optional<std::string>{"texture/etcna/title2_palette0.png"});
  CHECK_FALSE(imageTarget("README.txt"));
  CHECK_FALSE(imageTarget("map/mayo01/day.png"));
  CHECK_FALSE(imageTarget("map/background_day.png"));
  CHECK_FALSE(imageTarget("texture/etcna/title2.png"));
  CHECK_FALSE(imageTarget("texture/etcna/title2_paletteX.png"));
  CHECK_FALSE(imageTarget("other/mayo01/background_day.png"));
}

TEST_CASE("a PNG's size is read from its header") {
  const auto header = pngHeader(1536, 1280);
  const auto size = pngSize(header);
  REQUIRE(size);
  CHECK(size->width == 1536);
  CHECK(size->height == 1280);
  CHECK_FALSE(pngSize(pngHeader(0, 10)));
  auto broken = pngHeader(10, 10);
  broken.at(1) = std::byte{'X'};
  CHECK_FALSE(pngSize(broken));
  CHECK_FALSE(pngSize(std::span<const std::byte>{header.data(), 10}));
}

TEST_CASE("the pack is used until the player turns it off, and only with images in it") {
  const std::filesystem::path data =
      std::filesystem::temp_directory_path() / "dwe_custom_images_test";
  std::filesystem::remove_all(data);
  CHECK(customImagesEnabled(data));
  CHECK(customImageCount(data) == 0);
  CHECK_FALSE(activeCustomImagesPack(data));
  REQUIRE(setCustomImagesEnabled(data, false));
  CHECK_FALSE(customImagesEnabled(data));
  REQUIRE(setCustomImagesEnabled(data, true));
  CHECK(customImagesEnabled(data));
  std::filesystem::create_directories(customImagesPack(data) / "map" / "mayo01");
  CHECK_FALSE(activeCustomImagesPack(data));
  const auto header = pngHeader(1536, 1280);
  {
    std::ofstream file{customImagesPack(data) / "map" / "mayo01" / "background_day.png",
                       std::ios::binary};
    file.write(reinterpret_cast<const char*>(header.data()), header.size());
  }
  CHECK(customImageCount(data) == 1);
  CHECK(activeCustomImagesPack(data) == std::optional{customImagesPack(data)});
  REQUIRE(setCustomImagesEnabled(data, false));
  CHECK_FALSE(activeCustomImagesPack(data));
  REQUIRE(removeCustomImages(data));
  CHECK(customImageCount(data) == 0);
  std::filesystem::remove_all(data);
}

} // namespace dwe::app
