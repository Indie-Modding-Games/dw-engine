#pragma once

#include <DuelTables.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "DuelExtractors.hpp"
#include "DuelFixtures.hpp"
#include "MountedFixtureDisc.hpp"
#include "base_pack.hpp"
#include "disc_fixtures.hpp"
#include "tim_builder.hpp"
#include "written_pack.hpp"

// A made-up card game disc: B.DRV with three cards, two decks and their art, P.DRV with the
// computer's card lists.
namespace dwe::dwx::testing::duel_disc {

namespace duel = dwe::formats::duel;
using dwe::formats::disc::ReleaseGame;

inline constexpr std::size_t CardCount = 3;

inline std::vector<std::byte> artTim(std::uint16_t width, std::uint16_t height) {
  namespace image = dwe::formats::image;
  std::vector<image::Color15> clut;
  clut.reserve(256);
  for (std::uint16_t colour = 0; colour < 256; ++colour) {
    const unsigned blue = static_cast<unsigned>(colour >> 3U) << 10U;
    clut.push_back(static_cast<image::Color15>((colour & 0x1FU) | blue));
  }
  std::vector<std::byte> pixels(std::size_t{width} * 2 * height, std::byte{7});
  return image::test::buildTim(image::test::indexedTim(
      image::TimPixelMode::Indexed8, {.x = 704, .y = 248, .width = 256, .height = 1}, clut,
      {.x = 320, .y = 0, .width = width, .height = height}, pixels));
}

inline std::vector<std::byte> cardDrive() {
  duel::test::DriveImage drive;
  drive.addFile("CARD2.CDD", std::move(duel::test::cardTable()).take());
  drive.addFile("DECK2.DEK", std::move(duel::test::deckTable(2)).take());
  for (std::size_t card = 0; card < CardCount; ++card) {
    drive.addFile(std::format("CARD/LC{:03}.TIM", card), artTim(32, 64));
  }
  drive.addFile("MATCH/000.ARC", std::vector<std::byte>(16));
  return drive.build();
}

// The duel overlay at the US layout's addresses, every card list naming card 0.
inline std::vector<std::byte> overlayDrive() {
  const duel::DuelLayout layout = *duel::findDuelLayout("us");
  duel::test::DriveImage drive;
  drive.addFile("KAWSEG.BIN", std::vector<std::byte>((layout.reviveCards - layout.overlayLoad) +
                                                     (layout.reviveCount * 2)));
  return drive.build();
}

inline const OutputFile* duelOutputOf(const ExtractionRun& run, std::string_view id) {
  for (const OutputFile& output : run.outputs) {
    if (output.id.str() == id) {
      return &output;
    }
  }
  return nullptr;
}

inline std::string textOf(const ExtractionRun& run, std::string_view id) {
  const OutputFile* output = duelOutputOf(run, id);
  REQUIRE_MESSAGE(output != nullptr, id);
  return {reinterpret_cast<const char*>(output->bytes.data()), output->bytes.size()};
}

struct CardFixture {
  CardFixture() {
    fixtures::IsoBuilder builder;
    builder.addFile("B.DRV", cardDrive());
    builder.addFile("P.DRV", overlayDrive());
    mounted.mount(builder);
  }

  MountedFixtureDisc mounted;
  DiscInfo info{.volumeId = "FIXTURE",
                .executablePath = "SLUS_013.28",
                .executableSha1 = "",
                .version = "us",
                .game = ReleaseGame::Duel};
};

// The card game's extractors run on the fixture, with the pack they write checked.
inline ExtractionRun extractedFixture() {
  const CardFixture fixture;
  const Disc disc{*fixture.mounted.source, fixture.mounted.volume, fixture.info};
  auto run = runExtractors(disc, duelExtractors());
  REQUIRE_MESSAGE(run.has_value(), run.error().message);
  CHECK(problemsOfWrittenPack(*run, fixture.info, duelPackSpec()) == "");
  return std::move(*run);
}

} // namespace dwe::dwx::testing::duel_disc
