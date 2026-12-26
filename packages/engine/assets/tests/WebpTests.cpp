#include <AssetsContentCheck.hpp>
#include <AssetsWebp.hpp>

#include <doctest/doctest.h>
#include <webp/encode.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

using dwe::assets::decodePicture;
using dwe::assets::decodeWebp;
using dwe::assets::encodePng;
using dwe::assets::Image;
using dwe::assets::inspectWebp;
using dwe::assets::openAsset;

namespace {

Image gradient(std::uint32_t width, std::uint32_t height) {
  Image image{.width = width, .height = height, .pixels = {}};
  for (std::uint32_t y = 0; y < height; ++y) {
    for (std::uint32_t x = 0; x < width; ++x) {
      for (const std::uint32_t channel : {x * 7, y * 5, x + y, 255 - x}) {
        image.pixels.push_back(static_cast<std::byte>(channel & 0xff));
      }
    }
  }
  return image;
}

std::vector<std::byte> encodeWebp(const Image& image, bool lossless = true) {
  const auto* rgba = reinterpret_cast<const std::uint8_t*>(image.pixels.data());
  const int width = static_cast<int>(image.width);
  const int height = static_cast<int>(image.height);
  std::uint8_t* encoded = nullptr;
  const std::size_t size = lossless
                               ? WebPEncodeLosslessRGBA(rgba, width, height, width * 4, &encoded)
                               : WebPEncodeRGBA(rgba, width, height, width * 4, 90.0F, &encoded);
  REQUIRE(size > 0);
  const auto bytes = std::as_bytes(std::span{encoded, size});
  std::vector<std::byte> webp{bytes.begin(), bytes.end()};
  WebPFree(encoded);
  return webp;
}

// A lossless header that asks for `side` x `side` pixels and has none of them.
std::vector<std::byte> forgedHeader(std::uint32_t side) {
  std::vector<std::byte> webp = encodeWebp(gradient(4, 4));
  constexpr std::size_t SizeOffset = 21; // after RIFF, WEBP, VP8L, its length and the signature
  const std::uint32_t packed = (side - 1) | ((side - 1) << 14);
  for (std::size_t i = 0; i < 4; ++i) {
    webp[SizeOffset + i] = static_cast<std::byte>((packed >> (8 * i)) & 0xff);
  }
  return webp;
}

} // namespace

TEST_CASE("a lossless WebP decodes to the same pixels") {
  const Image image = gradient(37, 21);
  const auto decoded = decodeWebp(encodeWebp(image));
  REQUIRE(decoded.has_value());
  CHECK(decoded->width == 37);
  CHECK(decoded->height == 21);
  CHECK(decoded->pixels == image.pixels);
}

TEST_CASE("a lossy WebP keeps its size and its transparency") {
  const Image image = gradient(64, 48);
  const std::vector<std::byte> webp = encodeWebp(image, false);
  const auto header = inspectWebp(webp);
  REQUIRE(header.has_value());
  CHECK(header->alpha);
  const auto decoded = decodeWebp(webp);
  REQUIRE(decoded.has_value());
  REQUIRE(decoded->pixels.size() == image.pixels.size());
  for (std::size_t i = 3; i < image.pixels.size(); i += 4) {
    REQUIRE(decoded->pixels[i] == image.pixels[i]);
  }
}

TEST_CASE("a picture is read in the format of its bytes") {
  const Image image = gradient(5, 3);
  const auto png = encodePng(image);
  REQUIRE(png.has_value());
  for (const auto& bytes : {*png, encodeWebp(image)}) {
    const auto decoded = decodePicture(bytes);
    REQUIRE(decoded.has_value());
    CHECK(decoded->pixels == image.pixels);
  }
}

TEST_CASE("bytes that are not a whole WebP fail with a message") {
  const std::vector<std::byte> whole = encodeWebp(gradient(64, 64));
  CHECK_FALSE(inspectWebp({}).has_value());
  CHECK_FALSE(inspectWebp(std::array<std::byte, 12>{}).has_value());

  for (const std::size_t kept : {std::size_t{12}, std::size_t{20}, whole.size() / 2}) {
    CAPTURE(kept);
    const auto cut = decodeWebp(std::span{whole}.first(kept));
    REQUIRE_FALSE(cut.has_value());
    CHECK(cut.error().message.contains("the WebP file is cut"));
  }
}

TEST_CASE("a WebP with broken data fails instead of giving a wrong picture") {
  std::vector<std::byte> broken = encodeWebp(gradient(64, 64));
  std::ranges::fill(std::span{broken}.subspan(26), std::byte{0xff});
  CHECK_FALSE(decodeWebp(broken).has_value());
}

TEST_CASE("a WebP that asks for too many pixels is refused from its header") {
  CHECK(inspectWebp(forgedHeader(8192)).has_value());
  const auto header = inspectWebp(forgedHeader(8193));
  REQUIRE_FALSE(header.has_value());
  CHECK(header.error().message.contains("8193x8193"));
}

TEST_CASE("the content check opens WebP files") {
  const std::vector<std::byte> webp = encodeWebp(gradient(8, 8));
  CHECK(openAsset("webp", webp).has_value());
  CHECK_FALSE(openAsset("webp", std::span{webp}.first(webp.size() - 9)).has_value());
}
