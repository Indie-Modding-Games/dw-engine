#pragma once

#include <CoreError.hpp>
#include <ScriptLuaReader.hpp>
#include <VirtualFileSystem.hpp>

#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::dwx {

// The text of a pack asset, by id.
[[nodiscard]] core::Result<std::string> readPackText(const assets::VirtualFileSystem& files,
                                                     std::string_view id);

// Every story module of the packs with the packs' story patches applied, read back, by the script
// id it returns. Notes say which were patched and which have no offsets. Given `maps` (map ids by
// number), a warp can name its map by id.
[[nodiscard]] core::Result<std::map<std::uint16_t, formats::script::LuaListing>>
readStoryModules(const assets::VirtualFileSystem& files, std::vector<std::string>& notes,
                 std::span<const std::string> maps = {});

} // namespace dwe::dwx
