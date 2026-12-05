#pragma once

#include <CoreError.hpp>

#include <cstdint>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace dwe::assets {
class VirtualFileSystem;
} // namespace dwe::assets

namespace dwe::session {

// MAPHEAD's line tables, by section: a section that is a run of JUMP_TO to SHOW_TEXTBOX, as the
// text keys of those texts in their order (script_common.c: resolveMapHeadEntry reads entry i of
// the section and shows the text it jumps to). Read from the MAPHEAD listing, script/maphead.
using MapHeadLineTables = std::map<std::int32_t, std::vector<std::string>>;

// MAPHEAD's line tables of the last listing it read, parsed once for each content: every shop and
// service reads the same listing, and parsing it (a quarter of a megabyte) on a visit stalled the
// frame it opened on (#221). The game's systems share one (GameSystems::mapHeadLines).
class MapHeadLineCache {
public:
  core::Result<MapHeadLineTables> read(const assets::VirtualFileSystem& files);

private:
  std::mutex mutex_;
  std::string text_;
  std::optional<MapHeadLineTables> tables_;
};

core::Result<MapHeadLineTables> readMapHeadLineTables(const assets::VirtualFileSystem& files);
// Through `cache` when there is one.
core::Result<MapHeadLineTables> readMapHeadLineTables(const assets::VirtualFileSystem& files,
                                                      MapHeadLineCache* cache);

} // namespace dwe::session
