#include <CardDuelLoader.hpp>
#include <DuelTables.hpp>
#include <FileSystem.hpp>
#include <TempFolder.hpp>
#include <TestSupportUserAssets.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "DuelDiscFixture.hpp"
#include "DuelExtractors.hpp"
#include "DuelFixtures.hpp"
#include "MountedFixtureDisc.hpp"
#include "base_pack.hpp"
#include "disc_fixtures.hpp"
#include "dwx.hpp"
#include "tim_builder.hpp"
#include "written_pack.hpp"

using namespace dwe::dwx;
using namespace dwe::dwx::testing;
using dwe::formats::disc::ReleaseGame;
using dwe::test_support::TempFolder;
namespace card_duel = dwe::game::card_duel;
using namespace dwe::dwx::testing::duel_disc;

TEST_CASE("the card game's disc is supported where its tables are located") {
  CHECK(discKind("us", ReleaseGame::Duel) == DiscKind::Supported);
  CHECK(discKind("eu", ReleaseGame::Duel) == DiscKind::OtherVersion);
  CHECK(discKind("jp", ReleaseGame::Duel) == DiscKind::OtherVersion);
  CHECK(discKind("", ReleaseGame::Duel) == DiscKind::Unknown);
}

TEST_CASE("the card game's drives give a pack the card duel loads and dwx validate accepts") {
  const ExtractionRun run = extractedFixture();

  auto cards = card_duel::parseDuelCards(textOf(run, "duel/cards"));
  REQUIRE_MESSAGE(cards.has_value(), cards.error().message);
  REQUIRE(cards->size() == CardCount);
  CHECK((*cards)[0].kind == card_duel::CardKind::Creature);
  CHECK((*cards)[0].creature.hp == 900);
  CHECK((*cards)[0].support.priority == 1);
  CHECK((*cards)[0].support.conditions.size() == 1);
  CHECK((*cards)[0].support.actions.size() == 1);
  CHECK((*cards)[1].kind == card_duel::CardKind::Option);
  CHECK((*cards)[2].kind == card_duel::CardKind::Evolve);
  auto decks = card_duel::parseDuelDecks(textOf(run, "duel/decks"));
  REQUIRE_MESSAGE(decks.has_value(), decks.error().message);
  REQUIRE(decks->size() == 2);
  CHECK((*decks)[0].stageArg == 0x93);
  auto ai = card_duel::parseDuelAiLists(textOf(run, "duel/ai"));
  REQUIRE_MESSAGE(ai.has_value(), ai.error().message);
  const auto data =
      card_duel::makeCardDuelData(std::move(*cards), std::move(*decks), std::move(*ai));
  CHECK_MESSAGE(data.has_value(), (data ? std::string{} : data.error().message));

  const std::string texts = textOf(run, "text/en/duel_cards");
  CHECK(texts.contains("card_name.0000: \"Alpha\""));
  CHECK(texts.contains("card_text.0000: \"Line one{br}Line {specialty:0} two\""));
  CHECK(texts.contains("deck_owner.0000: \"Owner\""));
  for (std::size_t card = 0; card < CardCount; ++card) {
    CHECK(duelOutputOf(run, std::format("duel/art/large/{:03}", card)) != nullptr);
  }

  const auto drive = std::ranges::find(run.files, std::string{"B.DRV"},
                                       [](const FileReport& report) { return report.file.path; });
  REQUIRE(drive != run.files.end());
  CHECK(drive->status == FileStatus::Partial);
  CHECK(std::ranges::contains(drive->unknowns,
                              std::string{"B.DRV: 1 files in MATCH not extracted yet"}));
}

TEST_CASE("an output folder that holds the other disc's pack is refused, even with force") {
  const TempFolder temp;
  const std::filesystem::path folder = temp.path() / "content/base";
  std::filesystem::create_directories(folder);
  std::ofstream{folder / "pack.yaml"} << "id: base\nversion: 0.1.0\nlayer: base\n";
  const auto refused = prepareOutputFolder(folder, true, duelPackSpec());
  REQUIRE_FALSE(refused.has_value());
  CHECK(refused.error().message.contains("'base'"));
  CHECK(std::filesystem::exists(folder / "pack.yaml"));
}

TEST_CASE("the user's disc: the card game's disc extracts into a pack the card duel loads") {
  const auto image = dwe::test_support::userCardDisc();
  if (!image) {
    return;
  }
  const auto identity = identifyDisc(*image);
  REQUIRE_MESSAGE(identity.has_value(), identity.error().message);
  CHECK(identity->game == ReleaseGame::Duel);
  CHECK(identity->kind == DiscKind::Supported);

  const TempFolder temp;
  const std::filesystem::path folder = temp.path() / "duel_base";
  const std::unique_ptr<std::FILE, decltype(&std::fclose)> report{std::tmpfile(), &std::fclose};
  const auto extracted = extractBasePack(*image, folder, false, report.get());
  REQUIRE_MESSAGE(extracted.has_value(), extracted.error().message);

  const dwe::assets::DiskFileSystem disk;
  const std::array roots{folder};
  const auto vfs =
      dwe::assets::VirtualFileSystem::mount(disk, roots, dwe::assets::PackOrigin::Engine);
  REQUIRE_MESSAGE(vfs.has_value(), vfs.error().message);
  const auto data = card_duel::loadCardDuelData(*vfs);
  REQUIRE_MESSAGE(data.has_value(), data.error().message);
  REQUIRE(data->has_value());
  std::array<std::size_t, 3> kinds{};
  for (const card_duel::CardDef& card : (*data)->cards()) {
    ++kinds.at(static_cast<std::size_t>(card.kind));
  }
  CHECK(kinds == std::array<std::size_t, 3>{191, 102, 8});
  CHECK((*data)->decks().size() == 159);
  std::size_t pictures = 0;
  for (const auto& entry : std::filesystem::directory_iterator{folder / "duel/art/large"}) {
    pictures += entry.path().extension() == ".png" ? 1 : 0;
  }
  CHECK(pictures == 301);
}
