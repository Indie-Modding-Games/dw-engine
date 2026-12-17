#pragma once

#include <DiscIso9660.hpp>
#include <DiscSector.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <memory>
#include <utility>
#include <vector>

#include "base_pack.hpp"
#include "disc_fixtures.hpp"
#include "game_tables.hpp"
#include "written_pack.hpp"

namespace dwe::dwx::testing {

// A disc image built in memory and mounted the way dwx reads a disc, with the tables of its
// executable.
struct MountedFixtureDisc {
  void mount(fixtures::IsoBuilder& builder) {
    image = builder.build();
    source = std::make_unique<formats::disc::MemorySectorSource>(
        image, formats::disc::SectorLayout::Cooked);
    volume = *formats::disc::readIsoVolume(*source);
  }

  std::vector<std::byte> image;
  std::unique_ptr<formats::disc::MemorySectorSource> source;
  formats::disc::IsoVolume volume{.volumeId = {}, .volumeSectors = 0, .files = {}};
  GameTables tables;
};

// Runs every extractor on the disc with its tables; the running case fails when the run does or
// when the engine cannot load the pack written from it or dwx validate finds something wrong.
inline ExtractionRun checkedRunOf(const MountedFixtureDisc& mounted, const DiscInfo& info) {
  const Disc disc{*mounted.source, mounted.volume, info, &mounted.tables};
  auto run = runExtractors(disc, extractors());
  REQUIRE(run.has_value());
  CHECK(problemsOfWrittenPack(*run, info) == "");
  return std::move(*run);
}

} // namespace dwe::dwx::testing
