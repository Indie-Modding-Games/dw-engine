#pragma once

#include <ExeTables.hpp>
#include <ExecutableLayout.hpp>

#include <bytes/byte_cursor.hpp>

#include <array>
#include <cstddef>
#include <format>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// The reads every table of the executable is made of: records, scalars, strings behind pointers.
namespace dwe::formats::exe::table_reads {

using bytes::ByteCursor;

inline constexpr std::size_t InlineNameSize = 20;
inline constexpr std::size_t MaxTableStringLength = 256;

// The bytes of count records of stride bytes at a table's address.
inline core::Result<std::span<const std::byte>> tableBytes(const MemoryImage& image,
                                                           const TableLocation& table,
                                                           std::size_t stride,
                                                           std::string_view name) {
  if (!table.located()) {
    return core::fail(std::format("{} is not located for this version", name));
  }
  auto bytes = image.bytesAt(table.address, std::size_t{table.count} * stride);
  if (!bytes) {
    return core::fail(std::format("{}: {}", name, bytes.error().message));
  }
  return *bytes;
}

// Reads count records of stride bytes at the table's address; parse reads one record from a cursor
// over it.
template <typename T, typename Parse>
core::Result<std::vector<T>> readRecords(const MemoryImage& image, const TableLocation& table,
                                         std::string_view name, std::size_t stride, Parse parse) {
  auto bytes = tableBytes(image, table, stride, name);
  if (!bytes) {
    return std::unexpected{bytes.error()};
  }
  std::vector<T> records;
  records.reserve(table.count);
  for (std::size_t i = 0; i < table.count; ++i) {
    ByteCursor cursor{bytes->subspan(i * stride, stride)};
    records.push_back(parse(cursor));
  }
  return records;
}

// Reads a char[size] field: the bytes up to the first NUL.
inline std::string readFixedString(ByteCursor& cursor, std::size_t size) {
  const auto field = cursor.take(size);
  const auto end = std::ranges::find(field, std::byte{0});
  std::string text;
  std::ranges::transform(field.begin(), end, std::back_inserter(text),
                         [](std::byte b) { return static_cast<char>(b); });
  return text;
}

template <typename T, std::size_t N, typename Read>
std::array<T, N> readArray(Read read) {
  std::array<T, N> values{};
  std::ranges::generate(values, read);
  return values;
}

template <typename T>
core::Result<std::vector<T>> readScalars(const MemoryImage& image, const TableLocation& table,
                                         std::string_view name) {
  return readRecords<T>(image, table, name, sizeof(T), [](ByteCursor& c) {
    if constexpr (sizeof(T) == 1) {
      return static_cast<T>(c.u8());
    } else if constexpr (sizeof(T) == 2) {
      return static_cast<T>(c.u16());
    } else {
      return static_cast<T>(c.u32());
    }
  });
}

inline core::Result<std::vector<std::string>>
readNamedStringTable(const MemoryImage& image, const TableLocation& table, std::string_view name) {
  auto pointers = readScalars<std::uint32_t>(image, table, name);
  if (!pointers) {
    return std::unexpected{pointers.error()};
  }
  std::vector<std::string> strings;
  strings.reserve(pointers->size());
  for (std::size_t i = 0; i < pointers->size(); ++i) {
    if ((*pointers)[i] == 0) {
      strings.emplace_back(); // the US MOVE_NAMES ends with a null pointer for the last move
      continue;
    }
    auto text = image.stringAt((*pointers)[i], MaxTableStringLength);
    if (!text) {
      return core::fail(std::format("{}[{}]: {}", name, i, text.error().message));
    }
    strings.push_back(std::move(*text));
  }
  return strings;
}

// Assigns a table read by a reader to a field, or keeps the error.
template <typename T>
bool store(core::Result<T> read, T& field, core::Error& error) {
  if (!read) {
    error = std::move(read.error());
    return false;
  }
  field = std::move(*read);
  return true;
}

} // namespace dwe::formats::exe::table_reads

namespace dwe::formats::exe {

// The Chart detail's line, colour, sprite and inset records.
core::Result<EvolutionChartDetail> readChartDetail(const MemoryImage& image,
                                                   const ExeEvolutionLayout& layout);
core::Result<std::vector<TransportTarget>> readTransportTargets(const MemoryImage& image,
                                                                const ExeWorldLayout& layout);

} // namespace dwe::formats::exe
