#include <UiHostGfx.hpp>
#include <UiHostTables.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>

namespace dwe::ui {
namespace {

constexpr HostTexture PlainTexture = 1;
constexpr HostTexture MipmappedTexture = 2;
constexpr std::array<std::byte, 4> OnePixel{};

HostGfxTable gfxTable() {
  HostGfxTable table{};
  table.size = sizeof(HostGfxTable);
  table.texture_create = [](void*, std::uint32_t, std::uint32_t, const std::uint8_t*) {
    return PlainTexture;
  };
  table.texture_create_mipmapped = [](void*, std::uint32_t, std::uint32_t, const std::uint8_t*) {
    return MipmappedTexture;
  };
  return table;
}

HostTexture made(const HostGfxTable& table, bool mipmapped) {
  HostTables host{};
  host.gfx = &table;
  const auto texture = HostGfx{host}.createTexture(1, 1, OnePixel, mipmapped);
  REQUIRE(texture.has_value());
  return *texture;
}

} // namespace

TEST_CASE("a texture gets mip maps when asked, and only from a host that can make them") {
  HostGfxTable table = gfxTable();
  CHECK(made(table, false) == PlainTexture);
  CHECK(made(table, true) == MipmappedTexture);

  // A host of ABI 1.3: its table ends before the new call.
  table.size = offsetof(HostGfxTable, texture_create_mipmapped);
  CHECK(made(table, true) == PlainTexture);
  table = gfxTable();
  table.texture_create_mipmapped = nullptr;
  CHECK(made(table, true) == PlainTexture);
}

} // namespace dwe::ui
