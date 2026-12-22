#include "DuelExtractors.hpp"

#include <DuelCards.hpp>
#include <DuelTables.hpp>
#include <ImageTim.hpp>
#include <MemoryImage.hpp>

#include <array>
#include <cstddef>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "DuelDrive.hpp"
#include "DuelYaml.hpp"
#include "image_extractors.hpp"

namespace dwe::dwx {

namespace {

namespace duel = formats::duel;
using duel_drive::OpenDrive;
using duel_drive::openDrive;
using duel_yaml::addDocuments;
using duel_yaml::addTexts;
using duel_yaml::Document;

constexpr std::string_view CardDrive = "B.DRV";
constexpr std::string_view OverlayDrive = "P.DRV";
constexpr std::string_view CardTablePath = "CARD2.CDD";
constexpr std::string_view DeckTablePath = "DECK2.DEK";
constexpr std::string_view LargeArtFolder = "CARD/";
constexpr std::string_view BattleOverlayPath = "KAWSEG.BIN";

core::Result<void> addArt(Extraction& extraction, std::size_t card,
                          std::span<const std::byte> bytes, const std::string& source) {
  const auto tim = formats::image::readTim(bytes);
  if (!tim) {
    extraction.unknowns.push_back(
        std::format("{}: the art of card {} is not a TIM: {}", source, card, tim.error().message));
    return {};
  }
  const auto id = assets::AssetId::parse(std::format("duel/art/large/{:03}", card));
  if (!id) {
    return std::unexpected{id.error()};
  }
  return addTimImage(extraction, *id, *tim,
                     TimPlace{.source = source, .entry = std::nullopt, .offset = 0});
}

// The drive files this extractor takes; the rest are listed as unknowns by folder.
bool takenFromCardDrive(std::string_view path) {
  return path == CardTablePath || path == DeckTablePath ||
         (path.starts_with(LargeArtFolder) && path.ends_with(".TIM") &&
          path.substr(LargeArtFolder.size(), 2) == "LC");
}

bool handlesCardDrive(std::string_view path) {
  return path == CardDrive;
}

struct CardData {
  duel::CardTable cards;
  duel::DeckTable decks;
};

core::Result<CardData> readCardData(const OpenDrive& drive, Extraction& extraction) {
  const auto cardBytes = drive.file(CardTablePath);
  if (!cardBytes) {
    return std::unexpected{cardBytes.error()};
  }
  auto cards = duel::readCardTable(*cardBytes);
  if (!cards) {
    return core::fail(std::format("{}: {}", CardTablePath, cards.error().message));
  }
  const auto deckBytes = drive.file(DeckTablePath);
  if (!deckBytes) {
    return std::unexpected{deckBytes.error()};
  }
  auto decks = duel::readDeckTable(*deckBytes, cards->cards.size());
  if (!decks) {
    return core::fail(std::format("{}: {}", DeckTablePath, decks.error().message));
  }
  for (const auto& warning : cards->warnings) {
    extraction.unknowns.push_back(std::format("{}: {}", CardTablePath, warning));
  }
  for (const auto& warning : decks->warnings) {
    extraction.unknowns.push_back(std::format("{}: {}", DeckTablePath, warning));
  }
  return CardData{.cards = std::move(*cards), .decks = std::move(*decks)};
}

core::Result<void> addCardArt(Extraction& extraction, const OpenDrive& drive,
                              std::size_t cardCount) {
  for (std::size_t card = 0; card < cardCount; ++card) {
    const std::string path = std::format("{}LC{:03}.TIM", LargeArtFolder, card);
    const auto bytes = drive.file(path);
    if (!bytes) {
      extraction.unknowns.push_back(std::format("{}: {}", CardDrive, bytes.error().message));
      continue;
    }
    if (auto art = addArt(extraction, card, *bytes, drive.place(path)); !art) {
      return std::unexpected{art.error()};
    }
  }
  return {};
}

core::Result<Extraction> extractCardDrive(const Disc& disc, const formats::disc::IsoFile& file) {
  const auto drive = openDrive(disc, file);
  if (!drive) {
    return std::unexpected{drive.error()};
  }
  Extraction extraction = drive->extraction();
  const auto data = readCardData(*drive, extraction);
  if (!data) {
    return std::unexpected{data.error()};
  }
  const std::array documents{
      Document{.id = "duel/cards", .node = duel_yaml::cardsDocument(data->cards)},
      Document{.id = "duel/decks", .node = duel_yaml::decksDocument(data->decks)},
  };
  if (auto added = addDocuments(extraction, documents); !added) {
    return std::unexpected{added.error()};
  }
  if (auto added =
          addTexts(extraction, "duel_cards", duel_yaml::cardTexts(data->cards, data->decks));
      !added) {
    return std::unexpected{added.error()};
  }
  if (auto art = addCardArt(extraction, *drive, data->cards.cards.size()); !art) {
    return std::unexpected{art.error()};
  }
  duel_drive::listUntaken(extraction, *drive, takenFromCardDrive);
  extraction.notes.push_back(
      std::format("{} cards, {} decks", data->cards.cards.size(), data->decks.decks.size()));
  return extraction;
}

core::Result<duel::DuelLayout> layoutOf(const Disc& disc) {
  const auto layout = duel::findDuelLayout(disc.info().version);
  if (!layout) {
    return core::fail(std::format("the tables of the card game's version '{}' are not located",
                                  disc.info().version));
  }
  return *layout;
}

bool handlesOverlayDrive(std::string_view path) {
  return path == OverlayDrive;
}

core::Result<Extraction> extractOverlayDrive(const Disc& disc, const formats::disc::IsoFile& file) {
  const auto layout = layoutOf(disc);
  if (!layout) {
    return std::unexpected{layout.error()};
  }
  const auto drive = openDrive(disc, file);
  if (!drive) {
    return std::unexpected{drive.error()};
  }
  const auto battleImage = drive->overlay(BattleOverlayPath, layout->overlayLoad);
  if (!battleImage) {
    return std::unexpected{battleImage.error()};
  }
  const auto battle = duel::readDuelBattleTables(*battleImage, *layout);
  if (!battle) {
    return core::fail(std::format("{}: {}", BattleOverlayPath, battle.error().message));
  }
  Extraction extraction;
  const std::array documents{Document{.id = "duel/ai", .node = duel_yaml::aiDocument(*battle)}};
  if (auto added = addDocuments(extraction, documents); !added) {
    return std::unexpected{added.error()};
  }
  extraction.notes.push_back(
      std::format("only the card lists of {} are taken; the rest is code", BattleOverlayPath));
  return extraction;
}

constexpr std::array Registry{
    Extractor{.name = "duel_cards", .handles = handlesCardDrive, .extract = extractCardDrive},
    Extractor{
        .name = "duel_overlays", .handles = handlesOverlayDrive, .extract = extractOverlayDrive},
};

} // namespace

std::span<const Extractor> duelExtractors() {
  return Registry;
}

} // namespace dwe::dwx
