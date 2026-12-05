#pragma once

#include <ExeOverlayTables.hpp>

#include <bytes/byte_cursor.hpp>

#include <algorithm>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "exe/ExeTableReads.hpp"

// The reads the overlay tables share: values, rows, points and the paths behind pointers.
namespace dwe::formats::exe::overlay {

using table_reads::tableBytes;

template <typename T>
core::Result<std::vector<T>> readValues(const MemoryImage& image, const TableLocation& table,
                                        std::string_view name) {
  return table_reads::readScalars<T>(image, table, name);
}

// Reads rows of width values: a T[count][width] array.
template <typename T>
core::Result<std::vector<std::vector<T>>> readRows(const MemoryImage& image,
                                                   const TableLocation& table, std::size_t width,
                                                   std::string_view name) {
  auto flat = readValues<T>(
      image, {.address = table.address, .count = table.count * static_cast<std::uint32_t>(width)},
      name);
  if (!flat) {
    return std::unexpected{flat.error()};
  }
  std::vector<std::vector<T>> rows;
  for (std::size_t row = 0; row < table.count; ++row) {
    const auto first = flat->begin() + static_cast<std::ptrdiff_t>(row * width);
    rows.emplace_back(first, first + static_cast<std::ptrdiff_t>(width));
  }
  return rows;
}

core::Result<std::vector<Point16>> readPoints(const MemoryImage& image, std::uint32_t address,
                                              std::size_t count, std::string_view name);

// A string through a pointer; a null pointer reads as an empty string.
core::Result<std::string> readPath(const MemoryImage& image, std::uint32_t pointer,
                                   std::string_view name);

core::Result<std::vector<std::string>> readPaths(const MemoryImage& image,
                                                 const TableLocation& table, std::string_view name);

} // namespace dwe::formats::exe::overlay
