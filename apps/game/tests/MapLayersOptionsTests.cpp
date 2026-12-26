#include <doctest/doctest.h>

#include <optional>
#include <string>

#include "core/settings/MapLayersOptions.hpp"
#include "core/settings/UserSettings.hpp"

namespace dwe::app {

TEST_CASE("Living maps and the camera's depth are on unless the player turned them off") {
  CHECK(mapLayersLook(MapSettings{}) == render::MapLayersLook{});
  const auto still = parseUserSettings("living_maps: false\n");
  REQUIRE(still.has_value());
  CHECK(mapLayersLook(still->maps) == render::MapLayersLook{.living = false, .cameraDepth = true});
  const auto flat = parseUserSettings("camera_depth: false\n");
  REQUIRE(flat.has_value());
  CHECK(mapLayersLook(flat->maps) == render::MapLayersLook{.living = true, .cameraDepth = false});
}

TEST_CASE("A slow processor stops the water unless the player chose living maps") {
  MapSettings slow{.flowDefault = false};
  CHECK(mapLayersLook(slow) ==
        render::MapLayersLook{.living = true, .cameraDepth = true, .flow = false});
  slow.livingMaps = true;
  CHECK(mapLayersLook(slow) == render::MapLayersLook{});
  UserSettings settings;
  settings.maps.flowDefault = false;
  const auto text = formatUserSettings(settings);
  REQUIRE(text.has_value());
  CHECK(text->find("living_maps") == std::string::npos);
}

TEST_CASE("Each choice about the map's layers is saved on its own") {
  UserSettings chosen;
  chosen.maps.cameraDepth = false;
  const auto text = formatUserSettings(chosen);
  REQUIRE(text.has_value());
  const auto read = parseUserSettings(*text);
  REQUIRE(read.has_value());
  CHECK_FALSE(read->maps.livingMaps.has_value());
  CHECK(read->maps.cameraDepth == std::optional<bool>{false});
}

} // namespace dwe::app
