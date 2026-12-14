#include <BattleAdapter.hpp>
#include <FileSystem.hpp>
#include <GameSession.hpp>
#include <PackYaml.hpp>
#include <StoryAdapter.hpp>
#include <StoryRunner.hpp>
#include <TournamentLookups.hpp>

#include <algorithm>
#include <format>
#include <optional>

namespace dwe::session {

core::Result<std::pair<std::uint16_t, core::YamlNode>>
tournamentMapListing(const assets::VirtualFileSystem& files, StoryAdapter* story) {
  const game::story::StoryRunner* runner = story != nullptr ? story->runner() : nullptr;
  const std::optional<std::uint16_t> script =
      runner != nullptr ? runner->map().script() : std::nullopt;
  if (!script) {
    return core::fail("no map script is active");
  }
  auto listing = readPackYaml(files, std::format("script/dg/{}", *script));
  if (!listing) {
    return std::unexpected{listing.error()};
  }
  return std::pair{*script, std::move(*listing)};
}

const assets::DigimonRow* tournamentRowOfNumber(const BattleAdapter* battle, std::int32_t number) {
  const assets::DigimonTable* table =
      battle != nullptr ? battle->tables().species().table() : nullptr;
  if (table == nullptr) {
    return nullptr;
  }
  const auto found = std::ranges::find(table->digimon, number, &assets::DigimonRow::index);
  return found != table->digimon.end() ? &*found : nullptr;
}

const assets::DigimonRow* tournamentRowOfId(const BattleAdapter* battle, std::string_view id) {
  const assets::DigimonTable* table =
      battle != nullptr ? battle->tables().species().table() : nullptr;
  return table != nullptr ? table->find(id) : nullptr;
}

const assets::DigimonRow* tournamentPartnerRow(const BattleAdapter& battle,
                                               const GameSession& session) {
  return battle.tables().species().table()->find(session.partner().state().species);
}

core::Result<const assets::DigimonRow*> knownTournamentPartnerRow(const BattleAdapter& battle,
                                                                  const GameSession& session) {
  const assets::DigimonRow* partner = tournamentPartnerRow(battle, session);
  if (partner == nullptr) {
    return core::fail(
        std::format("the partner's species {} is unknown", session.partner().state().species));
  }
  return partner;
}

bool tournamentSpeciesReady(const BattleAdapter* battle) {
  return battle != nullptr && battle->tables().species().table() != nullptr;
}

} // namespace dwe::session
