#include <dwe/test_support/temp_folder.hpp>

#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
#include <optional>

#include "custom_images/custom_images.hpp"

namespace dwe::app {
namespace {

void writeState(const std::filesystem::path& data, bool enabled) {
  std::ofstream file{data / CustomImagesFolder / CustomImagesStateFile,
                     std::ios::binary | std::ios::trunc};
  file << (enabled ? R"({"enabled": true})" : R"({"enabled": false})");
}

} // namespace

TEST_CASE("the pack is used until the player turns it off, and only with images in it") {
  const test_support::TempFolder folder;
  const std::filesystem::path& data = folder.path();
  CHECK(customImagesEnabled(data));
  CHECK(customImageCount(data) == 0);
  CHECK_FALSE(activeCustomImagesPack(data));
  std::filesystem::create_directories(customImagesPack(data) / "map" / "mayo01");
  writeState(data, false);
  CHECK_FALSE(customImagesEnabled(data));
  writeState(data, true);
  CHECK(customImagesEnabled(data));
  CHECK_FALSE(activeCustomImagesPack(data));
  std::ofstream{customImagesPack(data) / "map" / "mayo01" / "background_day.png", std::ios::binary}
      << "png";
  CHECK(customImageCount(data) == 1);
  CHECK(activeCustomImagesPack(data) == std::optional{customImagesPack(data)});
  writeState(data, false);
  CHECK_FALSE(activeCustomImagesPack(data));
}

} // namespace dwe::app
