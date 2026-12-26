#pragma once

#include <CoreError.hpp>

#include <string_view>

namespace dwe::assets {

class VirtualFileSystem;

// The key of a map's data that names the map whose figures it shares.
inline constexpr std::string_view FiguresOfKey = "figures_of";

// Whether a map with `figures_of` may share them: a map of the same pack that declares figures of
// its own, on a grid that is the same wherever they can be pushed or ridden to. A map without the
// key, or that does not load, passes: the second is for another check to say.
[[nodiscard]] core::Result<void> checkFiguresOf(const VirtualFileSystem& vfs,
                                                std::string_view mapId);

} // namespace dwe::assets
