#include "CardDuelLook.hpp"

#include <AssetId.hpp>
#include <CardDuelMusic.hpp>
#include <CardDuelSeats.hpp>
#include <CoreLog.hpp>
#include <VirtualFileSystem.hpp>

#include <format>
#include <string_view>
#include <utility>

namespace dwe::app {
namespace {

namespace duel = game::card_duel;

constexpr std::string_view ArtFolder = "duel/art/large/";
constexpr std::string_view FullArtFolder = "duel/art/full/";
constexpr std::string_view TableFolder = "duel/table/";
constexpr std::string_view PortraitFolder = "duel/portrait/";
constexpr std::string_view FaceFolder = "duel/face/";

std::string pictureName(std::string_view folder, duel::CardId card) {
  return std::format("{}{:03}", folder, card);
}

bool has(const assets::VirtualFileSystem& files, const std::string& name) {
  const auto id = assets::AssetId::parse(name);
  return id && files.resolve(*id) != nullptr;
}

// The document's path of a picture, or empty when no pack has it.
std::string pathOf(const assets::VirtualFileSystem& files, std::string_view folder,
                   const std::string& name) {
  const std::string asset = std::string{folder} + name;
  return !name.empty() && has(files, asset) ? "/" + asset : std::string{};
}

// The seat's portrait; without one, the face of its card.
CardDuelSeatLook seatLook(const assets::VirtualFileSystem& files, const duel::DuelSeat& seat) {
  CardDuelSeatLook look{.back = seat.back,
                        .portrait = pathOf(files, PortraitFolder, seat.portrait)};
  if (look.portrait.empty() && seat.face) {
    look.portrait = pathOf(files, FaceFolder, std::format("{:03}", *seat.face));
  }
  return look;
}

CardTableScore tableScore(const assets::VirtualFileSystem& files, std::string_view theme) {
  auto music = duel::loadDuelMusic(files);
  if (!music) {
    core::logWarning("[card_duel] {}", music.error().message);
    return {};
  }
  return {.track = music->trackFor(theme),
          .won = std::move(music->won),
          .lost = std::move(music->lost)};
}

std::optional<CardDuelCast> tableCast(const assets::VirtualFileSystem& files,
                                      std::string_view theme) {
  auto acts = duel::loadFigureActs(files);
  auto figures = duel::loadDuelFigures(files);
  if (!acts || !figures) {
    core::logWarning("[card_duel] {}", (acts ? figures.error() : acts.error()).message);
    return std::nullopt;
  }
  const auto table = figures->tables.find(theme);
  if (table == figures->tables.end()) {
    return std::nullopt;
  }
  CardDuelCast cast{.acts = std::move(*acts), .table = table->second, .creatures = {}};
  for (std::size_t side = 0; side < cast.creatures.size(); ++side) {
    const auto creature = figures->creatures.find(cast.table.places.at(side).species);
    if (creature != figures->creatures.end()) {
      cast.creatures.at(side) = creature->second;
    }
  }
  return cast;
}

} // namespace

std::string CardDuelLook::pictureOf(duel::CardId card) const {
  if (illustrated.contains(card)) {
    return "/" + pictureName(FullArtFolder, card);
  }
  return art.empty() ? std::string{} : pictureName(art, card);
}

CardDuelLook cardDuelLook(const assets::VirtualFileSystem& files, const duel::CardDuelData& data) {
  CardDuelLook look;
  if (has(files, pictureName(ArtFolder, 0))) {
    look.art = "/" + std::string{ArtFolder};
  }
  for (const duel::CardDef& card : data.cards()) {
    if (has(files, pictureName(FullArtFolder, card.id))) {
      look.illustrated.insert(card.id);
    }
  }
  return look;
}

CardDuelLook cardDuelLook(const assets::VirtualFileSystem& files, const duel::CardDuelData& data,
                          const duel::MatchSetup& setup) {
  CardDuelLook look = cardDuelLook(files, data);
  const auto seats = duel::loadDuelSeats(files);
  if (!seats) {
    core::logWarning("[card_duel] {}", seats.error().message);
    return look;
  }
  const duel::DuelSeat rival = seats->rivalWith(setup.duel.sides.at(setup.human ^ 1U).deckId);
  look.table = pathOf(files, TableFolder, rival.theme);
  look.cast = tableCast(files, rival.theme);
  if (look.table.empty()) {
    look.table = pathOf(files, TableFolder, seats->rival.theme);
  }
  look.seats = {seatLook(files, seats->player), seatLook(files, rival)};
  look.music = tableScore(files, rival.theme);
  return look;
}

} // namespace dwe::app
