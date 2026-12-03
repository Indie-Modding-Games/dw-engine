// Co-op free roam (#450): where the other players stand, the HUD's list of players elsewhere and
// the zone notices.

#include <doctest/doctest.h>

#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "coop/roam/CoopRoam.hpp"

using namespace dwe::app;
namespace coop = dwe::game::coop;

namespace {

std::string zoneOf(std::string_view mapId) {
  if (mapId.starts_with("drim")) {
    return "main.map_names.0040";
  }
  if (mapId.starts_with("twn")) {
    return "main.map_names.0003";
  }
  return {};
}

} // namespace

TEST_CASE("the roster says where every other player stands") {
  const coop::Roster roster{
      .revision = 4,
      .players = {{.id = 0, .name = "Host", .partnerSpecies = {}, .mapId = "twn01"},
                  {.id = 1, .name = "Me", .partnerSpecies = {}, .mapId = "drim01"},
                  {.id = 2, .name = "Ana", .partnerSpecies = {}, .mapId = {}}}};
  CHECK(coopWhereOf(roster, 1) ==
        std::vector<CoopWhere>{{.id = 0, .mapId = "twn01"}, {.id = 2, .mapId = {}}});
}

TEST_CASE("players on another map are listed with their zone, never those here or unplaced") {
  const CoopWhereabouts where{zoneOf};
  const std::vector<CoopWhere> others{
      {.id = 2, .mapId = "drim01"}, {.id = 0, .mapId = "twn01"}, {.id = 3, .mapId = {}}};
  CHECK(where.elsewhere(others, "twn01") ==
        std::vector<CoopElsewhere>{{.id = 2, .zoneKey = "main.map_names.0040"}});
  CHECK(where.elsewhere(others, "mayo01") ==
        std::vector<CoopElsewhere>{{.id = 0, .zoneKey = "main.map_names.0003"},
                                   {.id = 2, .zoneKey = "main.map_names.0040"}});
}

TEST_CASE("a zone notice when another player enters a zone with another name, at most every 10 s") {
  CoopWhereabouts where{zoneOf};
  std::vector<CoopWhere> others{{.id = 2, .mapId = "twn01"}};
  // The first place says nothing.
  CHECK(where.update(others, "twn01", 0.0).empty());
  others[0].mapId = "twn02";
  CHECK(where.update(others, "twn01", 1.0).empty());
  others[0].mapId = "drim01";
  CHECK(where.update(others, "twn01", 2.0) ==
        std::vector<CoopZoneNotice>{{.id = 2, .zoneKey = "main.map_names.0040"}});
  // Inside the same zone, and a nameless map, say nothing.
  others[0].mapId = "drim02";
  CHECK(where.update(others, "twn01", 3.0).empty());
  others[0].mapId = "nameless";
  CHECK(where.update(others, "twn01", 20.0).empty());
  // Back to a zone too soon after a notice says nothing; later it does.
  others[0].mapId = "twn03";
  CHECK(where.update(others, "mayo01", 25.0) ==
        std::vector<CoopZoneNotice>{{.id = 2, .zoneKey = "main.map_names.0003"}});
  others[0].mapId = "drim01";
  CHECK(where.update(others, "mayo01", 26.0).empty());
  // Coming to this player's map always says so.
  others[0].mapId = "mayo01";
  CHECK(where.update(others, "mayo01", 27.0) ==
        std::vector<CoopZoneNotice>{{.id = 2, .zoneKey = {}}});
  // A player that left and joins again starts over.
  CHECK(where.update({}, "mayo01", 28.0).empty());
  others[0].mapId = "drim01";
  CHECK(where.update(others, "mayo01", 29.0).empty());
}

TEST_CASE("a guest in free roam goes to a group map only while the host is on it (#450)") {
  const coop::Roster roster{
      .revision = 1,
      .players = {{.id = 0, .name = "Ana", .partnerSpecies = {}, .mapId = "mgen01"},
                  {.id = 1, .name = "Bo", .partnerSpecies = {}, .mapId = "mgen02"}}};
  CHECK(coopMapOpenToGuest(false, nullptr, "twn01"));
  CHECK(coopMapOpenToGuest(true, &roster, "mgen01"));
  CHECK_FALSE(coopMapOpenToGuest(true, &roster, "mgen02"));
  CHECK_FALSE(coopMapOpenToGuest(true, nullptr, "mgen01"));
}

TEST_CASE("«Go to» takes a player to another on another map, a group map only with the host") {
  const coop::Roster roster{
      .revision = 1,
      .players = {{.id = 0, .name = "Ana", .partnerSpecies = {}, .mapId = "mgen01"},
                  {.id = 1, .name = "Bo", .partnerSpecies = {}, .mapId = "mgen02"},
                  {.id = 2, .name = "Cy", .partnerSpecies = {}, .mapId = {}}}};
  const auto none = std::function<bool(std::string_view)>{};
  const auto groups = std::function<bool(std::string_view)>{
      [](std::string_view map) { return map.starts_with("mgen"); }};
  CHECK(coopTravelOpen(none, roster, 1, "twn01"));
  CHECK(coopTravelOpen(none, roster, 0, "twn01"));
  CHECK_FALSE(coopTravelOpen(none, roster, 1, "mgen02"));
  CHECK_FALSE(coopTravelOpen(none, roster, 2, "twn01"));
  CHECK_FALSE(coopTravelOpen(none, roster, 3, "twn01"));
  CHECK(coopTravelOpen(groups, roster, 0, "twn01"));
  CHECK_FALSE(coopTravelOpen(groups, roster, 1, "twn01"));
}
