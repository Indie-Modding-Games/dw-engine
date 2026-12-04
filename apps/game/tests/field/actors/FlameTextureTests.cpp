#include <dwe/assets/file_system.hpp>
#include <dwe/assets/virtual_file_system.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <vector>

#include "field/actors/FlameTexture.hpp"

using dwe::app::flameStripFrame;
using dwe::app::flameStripPixels;
using dwe::app::FlameWidths;

TEST_CASE("anim.c animateEntityTexture: the flame species and their strips' widths") {
  dwe::assets::MemoryFileSystem memory;
  memory.addFile("game/pack.yaml", "id: game\nversion: 0.1.0\nlayer: base\napi: \"1.4\"\n");
  memory.addFile("game/digimon/mera/flame.yaml", "width: 120\n");
  memory.addFile("game/digimon/puti/flame.yaml", "width: 176\n");
  memory.addFile("game/digimon/agum/flame.yaml", "height: 3\n");
  const std::array roots{std::filesystem::path{"game"}};
  const auto files =
      dwe::assets::VirtualFileSystem::mount(memory, roots, dwe::assets::PackOrigin::Engine);
  REQUIRE_MESSAGE(files.has_value(), (files ? "" : files.error().message));
  const FlameWidths widths = FlameWidths::load(*files);
  CHECK(widths.of("digimon/mera/model") == 120U);
  CHECK(widths.of("digimon/puti/model") == 176U);
  CHECK_FALSE(widths.of("digimon/agum/model").has_value());
  CHECK_FALSE(widths.of("digimon/mera").has_value());
  CHECK_FALSE(widths.of("digimon/mera/other").has_value());
}

TEST_CASE("anim.c animateEntityTexture: the strip of each original frame") {
  // Even frames only: 2 on multiples of 6, else 1 on multiples of 4, else 0.
  const std::vector<std::uint32_t> twelve{2, 0, 1, 2, 1, 0};
  for (std::uint64_t frame = 0; frame < 24; ++frame) {
    if (frame % 2 != 0) {
      CHECK_FALSE(flameStripFrame(frame).has_value());
    } else {
      CHECK(flameStripFrame(frame) == twelve[(frame % 12) / 2]);
    }
  }
}

TEST_CASE("anim.c animateEntityTexture: a strip is 32 rows of its width, below the top one") {
  // A 8 x 128 image whose texels hold their row number.
  dwe::assets::Image image{.width = 8, .height = 128, .pixels = {}};
  for (std::uint32_t row = 0; row < image.height; ++row) {
    for (std::uint32_t column = 0; column < image.width * 4; ++column) {
      image.pixels.push_back(static_cast<std::byte>(row));
    }
  }
  const std::vector<std::byte> strip = flameStripPixels(image, 4, 1);
  REQUIRE(strip.size() == std::size_t{4} * 32 * 4);
  // Strip 1 starts at row 64.
  CHECK(strip.front() == std::byte{64});
  CHECK(strip.back() == std::byte{95});
  CHECK(flameStripPixels(image, 4, 3).empty());
  CHECK(flameStripPixels(image, 9, 0).empty());
}
