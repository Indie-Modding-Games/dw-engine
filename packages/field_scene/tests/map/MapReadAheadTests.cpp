#include <FileSystem.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <filesystem>
#include <vector>

#include "map/MapReadAhead.hpp"

namespace dwe::app {

TEST_CASE("a map read ahead is given once, and only for the map and the art it was read with") {
  using assets::MapArt;
  assets::MemoryFileSystem memory;
  memory.addFile("base/pack.yaml", "id: base\nversion: 1.0.0\nlayer: base\n");
  const auto files =
      assets::VirtualFileSystem::mount(memory, std::vector<std::filesystem::path>{"base"}).value();
  MapReadAhead ahead;
  CHECK_FALSE(ahead.take("town", MapArt::Classic).has_value());

  CHECK(ahead.start(files, "town", MapArt::Classic));
  CHECK_FALSE(ahead.start(files, "town", MapArt::Classic));
  const auto town = ahead.take("town", MapArt::Classic);
  REQUIRE(town.has_value());
  // No pack has it: the reader's own error comes back.
  CHECK_FALSE(town->has_value());
  CHECK_FALSE(ahead.take("town", MapArt::Classic).has_value());

  ahead.start(files, "town", MapArt::Classic);
  CHECK_FALSE(ahead.take("house", MapArt::Classic).has_value());

  // Another way out was taken during the fade: only the last map is kept.
  CHECK(ahead.start(files, "town", MapArt::Classic));
  CHECK(ahead.start(files, "house", MapArt::Classic));
  CHECK(ahead.take("house", MapArt::Classic).has_value());
  CHECK_FALSE(ahead.take("town", MapArt::Classic).has_value());

  ahead.start(files, "town", MapArt::Classic);
  ahead.drop();
  CHECK_FALSE(ahead.take("town", MapArt::Classic).has_value());

  ahead.allow(false);
  CHECK_FALSE(ahead.start(files, "town", MapArt::Classic));
  CHECK_FALSE(ahead.take("town", MapArt::Classic).has_value());
}

} // namespace dwe::app
