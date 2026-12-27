// The lead of a map the host is not on and the wild enemies a guest fights there (#450).
#include <CoopMapLead.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "support/Millis.hpp"

using namespace dwe::game::coop;
namespace net = dwe::net;

namespace {

using dwe::game::coop::test::ms;

} // namespace

TEST_CASE("the first guest on a host-less map leads it and the next by arrival takes over") {
  MapLeads leads;
  CHECK(leads.update(std::array{MapPresence{.id = 2, .mapId = "gias01"}}, "room08"));
  CHECK(leads.leadOf("gias01") == PlayerId{2});
  CHECK(leads.leads(2));
  // A guest with a lower id arriving later does not take it.
  CHECK_FALSE(leads.update(std::array{MapPresence{.id = 1, .mapId = "gias01"},
                                      MapPresence{.id = 2, .mapId = "gias01"},
                                      MapPresence{.id = 3, .mapId = "gias01"}},
                           "room08"));
  CHECK(leads.leadOf("gias01") == PlayerId{2});
  CHECK_FALSE(leads.leads(1));
  // The lead leaves the map: the next by arrival (id order within one tick) leads.
  CHECK(leads.update(std::array{MapPresence{.id = 1, .mapId = "gias01"},
                                MapPresence{.id = 2, .mapId = "gias02"},
                                MapPresence{.id = 3, .mapId = "gias01"}},
                     "room08"));
  CHECK(leads.leadOf("gias01") == PlayerId{1});
  CHECK(leads.leadOf("gias02") == PlayerId{2});
  CHECK(leads.maps() == std::vector<std::string>{"gias01", "gias02"});
  // The lead drops (no longer heard): guest 3 takes over; back, it queues behind.
  CHECK(leads.update(
      std::array{MapPresence{.id = 2, .mapId = "gias02"}, MapPresence{.id = 3, .mapId = "gias01"}},
      "room08"));
  CHECK(leads.leadOf("gias01") == PlayerId{3});
  CHECK_FALSE(leads.update(std::array{MapPresence{.id = 1, .mapId = "gias01"},
                                      MapPresence{.id = 2, .mapId = "gias02"},
                                      MapPresence{.id = 3, .mapId = "gias01"}},
                           "room08"));
  CHECK(leads.leadOf("gias01") == PlayerId{3});
}

TEST_CASE("the host's map has no guest lead") {
  MapLeads leads;
  const std::array guests{MapPresence{.id = 1, .mapId = "gias01"},
                          MapPresence{.id = 2, .mapId = "gias01"}};
  static_cast<void>(leads.update(guests, "room08"));
  CHECK(leads.leadOf("gias01") == PlayerId{1});
  CHECK(leads.update(guests, "gias01"));
  CHECK_FALSE(leads.leadOf("gias01"));
  CHECK_FALSE(leads.leads(1));
  CHECK(leads.maps().empty());
  // The host goes: the guest that came first leads again.
  CHECK(leads.update(guests, "room08"));
  CHECK(leads.leadOf("gias01") == PlayerId{1});
  CHECK_FALSE(leads.leadOf(""));
}

TEST_CASE("a wild enemy fought by one guest is not fought by another until that battle ends") {
  NpcEngagements engagements;
  engagements.engage(1, "gias01", {4, 5});
  CHECK(engagements.taken(2, "gias01", std::array<std::int16_t, 1>{5}));
  CHECK_FALSE(engagements.taken(1, "gias01", std::array<std::int16_t, 1>{5}));
  CHECK_FALSE(engagements.taken(2, "gias01", std::array<std::int16_t, 1>{6}));
  CHECK_FALSE(engagements.taken(2, "gias02", std::array<std::int16_t, 1>{5}));
  CHECK(engagements.slotsOn("gias01") == std::vector<std::size_t>{4, 5});
  CHECK(engagements.slotsOn("gias02").empty());

  // Not fighting yet: kept within the grace, then the battle is over once seen and stopped.
  engagements.update(std::array{MapPresence{.id = 1, .mapId = "gias01"}}, ms(0));
  engagements.update(std::array{MapPresence{.id = 1, .mapId = "gias01"}}, ms(1000));
  CHECK(engagements.size() == 1);
  engagements.update(std::array{MapPresence{.id = 1, .mapId = "gias01", .fighting = true}},
                     ms(9000));
  CHECK(engagements.size() == 1);
  engagements.update(std::array{MapPresence{.id = 1, .mapId = "gias01"}}, ms(20000));
  CHECK(engagements.size() == 0);

  // A battle that never shows ends after the grace; leaving the map or the session ends it too.
  engagements.engage(1, "gias01", {4});
  engagements.update(std::array{MapPresence{.id = 1, .mapId = "gias01"}}, ms(100));
  CHECK(engagements.size() == 1);
  engagements.update(std::array{MapPresence{.id = 1, .mapId = "gias01"}},
                     ms(100) + NpcEngagements::EngageGrace + ms(1));
  CHECK(engagements.size() == 0);
  engagements.engage(1, "gias01", {4});
  engagements.update(std::array{MapPresence{.id = 1, .mapId = "gias02"}}, ms(10));
  CHECK(engagements.size() == 0);
  engagements.engage(1, "gias01", {4});
  engagements.update({}, ms(10));
  CHECK(engagements.size() == 0);
  engagements.engage(2, "gias01", {4});
  engagements.leave(2);
  CHECK(engagements.size() == 0);
}
