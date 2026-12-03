#include <DynamicRegistry.hpp>

#include <doctest/doctest.h>

namespace dwe::modules {
namespace {

TEST_CASE("a mod's entries leave the registry with it, and an id is added once per kind") {
  DynamicRegistry registry;
  REQUIRE(registry.add({.kind = "panel", .id = "clock", .owner = "clock_mod", .handle = 7}));
  REQUIRE(registry.add({.kind = "panel", .id = "map", .owner = "map_mod", .handle = 8}));
  REQUIRE(registry.add({.kind = "hook", .id = "clock", .owner = "map_mod", .handle = 9}));
  const auto twice = registry.add({.kind = "panel", .id = "clock", .owner = "map_mod"});
  REQUIRE_FALSE(twice.has_value());
  CHECK(twice.error().message == "map_mod adds panel clock, which clock_mod added already");
  CHECK(registry.find("panel", "clock")->handle == 7);
  registry.removeOwner("map_mod");
  CHECK(registry.entriesOf("panel").size() == 1);
  CHECK(registry.find("hook", "clock") == nullptr);
}

} // namespace
} // namespace dwe::modules
