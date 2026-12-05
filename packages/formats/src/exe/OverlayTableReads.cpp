#include "exe/OverlayTableReads.hpp"

#include <format>
#include <utility>

namespace dwe::formats::exe::overlay {
namespace {

constexpr std::size_t PointSize = 4;
constexpr std::size_t MaxPathLength = 64;

} // namespace

core::Result<std::vector<Point16>> readPoints(const MemoryImage& image, std::uint32_t address,
                                              std::size_t count, std::string_view name) {
  auto bytes = image.bytesAt(address, count * PointSize);
  if (!bytes) {
    return core::fail(std::format("{}: {}", name, bytes.error().message));
  }
  bytes::ByteCursor c{*bytes};
  std::vector<Point16> points(count);
  std::ranges::generate(points, [&c] { return Point16{.x = c.i16(), .y = c.i16()}; });
  return points;
}

core::Result<std::string> readPath(const MemoryImage& image, std::uint32_t pointer,
                                   std::string_view name) {
  if (pointer == 0) {
    return std::string{};
  }
  auto text = image.stringAt(pointer, MaxPathLength);
  if (!text) {
    return core::fail(std::format("{}: {}", name, text.error().message));
  }
  return std::move(*text);
}

core::Result<std::vector<std::string>>
readPaths(const MemoryImage& image, const TableLocation& table, std::string_view name) {
  auto pointers = readValues<std::uint32_t>(image, table, name);
  if (!pointers) {
    return std::unexpected{pointers.error()};
  }
  std::vector<std::string> paths;
  for (std::size_t i = 0; i < pointers->size(); ++i) {
    auto path = readPath(image, (*pointers)[i], std::format("{}[{}]", name, i));
    if (!path) {
      return std::unexpected{path.error()};
    }
    paths.push_back(std::move(*path));
  }
  return paths;
}

} // namespace dwe::formats::exe::overlay
