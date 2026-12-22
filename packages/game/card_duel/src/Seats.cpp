#include <AssetsReadById.hpp>
#include <CardDuelSeats.hpp>
#include <VirtualFileSystem.hpp>
#include <YamlReader.hpp>

#include <type_traits>

namespace dwe::game::card_duel {

namespace {

using assets::YamlReader;
using core::YamlNode;

constexpr std::string_view SeatsContext = "duel/seats.yaml";
constexpr std::string_view PlayerBack = "book";
constexpr std::string_view RivalBack = "snowflake";

std::string optionalName(YamlReader& reader, const YamlNode& mapping, std::string_view key) {
  const YamlNode* value = mapping.isMapping() ? mapping.find(key) : nullptr;
  return value == nullptr ? std::string{} : reader.text(*value);
}

std::optional<std::uint16_t> optionalCard(YamlReader& reader, const YamlNode& mapping) {
  const YamlNode* value = mapping.isMapping() ? mapping.find("face") : nullptr;
  return value == nullptr ? std::nullopt : std::optional{reader.integer<std::uint16_t>(*value)};
}

DuelSeat readSeat(YamlReader& reader, const YamlNode& node) {
  return {.theme = optionalName(reader, node, "theme"),
          .back = optionalName(reader, node, "back"),
          .portrait = optionalName(reader, node, "portrait"),
          .face = optionalCard(reader, node)};
}

DuelSeats builtInSeats() {
  return {.player = {.theme = {}, .back = std::string{PlayerBack}, .portrait = {}, .face = {}},
          .rival = {.theme = {}, .back = std::string{RivalBack}, .portrait = {}, .face = {}},
          .decks = {}};
}

} // namespace

DuelSeat DuelSeats::rivalWith(std::optional<std::uint16_t> deck) const {
  DuelSeat seat = rival;
  const auto found = deck ? decks.find(*deck) : decks.end();
  if (found == decks.end()) {
    return seat;
  }
  const auto take = [](auto& to, const auto& from) {
    if (from != std::remove_cvref_t<decltype(from)>{}) {
      to = from;
    }
  };
  take(seat.theme, found->second.theme);
  take(seat.back, found->second.back);
  take(seat.portrait, found->second.portrait);
  take(seat.face, found->second.face);
  return seat;
}

core::Result<DuelSeats> parseDuelSeats(std::string_view yaml) {
  auto document = assets::readYamlDocument(yaml, SeatsContext, "the duel seats",
                                           {"player", "rival"}, {"decks"});
  if (!document) {
    return std::unexpected{document.error()};
  }
  auto& [root, reader] = *document;
  DuelSeats seats;
  const YamlNode& player = reader.field(root, "player");
  const YamlNode& rival = reader.field(root, "rival");
  reader.expectKeys(player, "the player's seat", {}, {"theme", "back", "portrait", "face"});
  reader.expectKeys(rival, "the rival's seat", {}, {"theme", "back", "portrait", "face"});
  seats.player = readSeat(reader, player);
  seats.rival = readSeat(reader, rival);
  if (const YamlNode* decks = root.find("decks")) {
    for (const YamlNode& node : reader.sequence(*decks, "decks")) {
      if (reader.expectKeys(node, "a deck's seat", {"id"}, {"theme", "back", "portrait", "face"})) {
        seats.decks.insert_or_assign(reader.integer<std::uint16_t>(reader.field(node, "id")),
                                     readSeat(reader, node));
      }
    }
  }
  return reader.finish(std::move(seats), SeatsContext);
}

core::Result<DuelSeats> loadDuelSeats(const assets::VirtualFileSystem& vfs) {
  auto id = assets::AssetId::parse(SeatsAssetId);
  if (!id) {
    return std::unexpected{id.error()};
  }
  if (vfs.resolve(*id) == nullptr) {
    return builtInSeats();
  }
  auto text = assets::readDocumentText(vfs, SeatsAssetId);
  if (!text) {
    return std::unexpected{text.error()};
  }
  return parseDuelSeats(*text);
}

} // namespace dwe::game::card_duel
