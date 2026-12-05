#pragma once

#include <CoreError.hpp>
#include <SessionMapHeadLines.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace dwe::session {

// The text keys of the MAPHEAD lines a menu of the story shows (resolveMapHeadEntry), from the line
// tables it reads on its first visit.
class MapHeadLineKeys {
public:
  // Through `cache` when there is one (GameSystems::mapHeadLines).
  explicit MapHeadLineKeys(const assets::VirtualFileSystem* files,
                           std::shared_ptr<MapHeadLineCache> cache = nullptr)
      : files_(files), cache_(std::move(cache)) {}

  // Reads the tables once; a failure is logged under `port` ("[port:<port>]") and they stay unread.
  void load(std::string_view port);
  // Reads the tables once, without the packs a no-op.
  core::Result<void> tryLoad();
  [[nodiscard]] bool loaded() const { return tables_.has_value(); }
  // Entry `line` of `section`; empty when the tables are unread or MAPHEAD's listing lacks it.
  [[nodiscard]] std::string keyOf(std::int32_t section, std::int32_t line) const;

private:
  const assets::VirtualFileSystem* files_ = nullptr;
  std::shared_ptr<MapHeadLineCache> cache_;
  std::optional<MapHeadLineTables> tables_;
};

} // namespace dwe::session
