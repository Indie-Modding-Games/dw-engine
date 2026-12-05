#pragma once

#include <CoreError.hpp>
#include <SessionMapHeadLines.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace dwe::session {

// The text keys of the MAPHEAD lines a menu of the story shows (resolveMapHeadEntry), from the line
// tables it reads on its first visit.
class MapHeadLineKeys {
public:
  explicit MapHeadLineKeys(const assets::VirtualFileSystem* files) : files_(files) {}

  // Reads the tables once; a failure is logged under `port` ("[port:<port>]") and they stay unread.
  void load(std::string_view port);
  // Reads the tables once, without the packs a no-op.
  core::Result<void> tryLoad();
  [[nodiscard]] bool loaded() const { return tables_.has_value(); }
  // Entry `line` of `section`; empty when the tables are unread or MAPHEAD's listing lacks it.
  [[nodiscard]] std::string keyOf(std::int32_t section, std::int32_t line) const;

private:
  const assets::VirtualFileSystem* files_ = nullptr;
  std::optional<MapHeadLineTables> tables_;
};

} // namespace dwe::session
