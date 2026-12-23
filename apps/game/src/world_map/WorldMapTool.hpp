#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

namespace dwe::app {

// What the buttons of the world map do, whichever way they are pressed: a button of the document
// (world_map_tool), a key or a button of the pad.
enum class WorldMapTool : std::uint8_t {
  ZoomIn,
  ZoomOut,
  Home,
  Filters,
  Search,
  Legend,
  Goal,
  // The next of the players of a co-op game, for confirm to go to.
  Friend,
  Enter,
  CloseCard,
  ClearGoal,
};

inline constexpr std::array WorldMapToolNames{
    std::pair{WorldMapTool::ZoomIn, std::string_view{"zoom_in"}},
    std::pair{WorldMapTool::ZoomOut, std::string_view{"zoom_out"}},
    std::pair{WorldMapTool::Home, std::string_view{"home"}},
    std::pair{WorldMapTool::Filters, std::string_view{"filters"}},
    std::pair{WorldMapTool::Search, std::string_view{"search"}},
    std::pair{WorldMapTool::Legend, std::string_view{"legend"}},
    std::pair{WorldMapTool::Goal, std::string_view{"goal"}},
    std::pair{WorldMapTool::Friend, std::string_view{"friend"}},
    std::pair{WorldMapTool::Enter, std::string_view{"enter"}},
    std::pair{WorldMapTool::CloseCard, std::string_view{"close_card"}},
    std::pair{WorldMapTool::ClearGoal, std::string_view{"clear_goal"}},
};

[[nodiscard]] constexpr std::optional<WorldMapTool> worldMapToolOf(std::string_view name) {
  for (const auto& [tool, itsName] : WorldMapToolNames) {
    if (itsName == name) {
      return tool;
    }
  }
  return std::nullopt;
}

} // namespace dwe::app
