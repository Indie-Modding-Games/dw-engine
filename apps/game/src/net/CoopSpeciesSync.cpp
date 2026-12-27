#include "net/CoopSpeciesSync.hpp"

#include <FieldParts.hpp>
#include <OnlineContent.hpp>

#include <optional>

#include "coop/hud/CoopHud.hpp"
#include "coop/lobby/CoopScreen.hpp"
#include "play/session/PlaySession.hpp"

namespace dwe::app {
namespace {

std::optional<std::string> standInOf(CoopScreen& lobby, const PlaySession& play,
                                     std::string_view species) {
  const CoopLobbySpecies inPlay = lobby.species();
  const auto level = inPlay.desk().missingLevel(species);
  const assets::DigimonTable* table = play.speciesTable();
  return level && table != nullptr ? session::standInSpecies(*table, inPlay.desk().own(), *level)
                                   : std::nullopt;
}

} // namespace

void shareCoopSpecies(const CoopContext& context, PlaySession& play) {
  CoopLobbySpecies species = context.lobby.species();
  species.bring(play.partnerSpecies());
  if (context.lobby.isHost()) {
    for (const assets::MapNpc& npc : play.scene().queries().map().npcs) {
      if (npc.digimon) {
        species.meetWild(*npc.digimon);
      }
    }
  }
  species.flush();
  for (const game::coop::SpeciesNotice& notice : species.takeNotices()) {
    context.hud.noticeNext(notice.wild      ? CoopSpeciesWildText
                           : notice.differs ? CoopSpeciesDiffersText
                                            : CoopSpeciesMissingText,
                           {.name = notice.name, .key = {}}, CoopFieldNoticeSeconds);
  }
}

void drawStandIns(const CoopContext& context, PlaySession& play) {
  play.scene().parts().actors.speciesModels.looks().standIn =
      [lobby = &context.lobby, game = &play](std::string_view species) {
        return standInOf(*lobby, *game, species);
      };
}

void dropStandIns(PlaySession& play) {
  play.scene().parts().actors.speciesModels.looks().standIn = {};
}

BattlesApart battlesApart(const CoopContext& context, bool leading) {
  BattlesApart apart{.players = {}, .others = {}, .now = context.state.now};
  const CoopState& state = context.state;
  const game::coop::PlayerId self =
      state.guestWorld ? state.guestWorld->self() : game::coop::HostPlayerId;
  const std::optional<game::coop::Roster> roster =
      state.hostWorld    ? std::optional{state.hostWorld->authority().roster()}
      : state.guestWorld ? state.guestWorld->roster()
                         : std::nullopt;
  if (!roster || (state.guestWorld && !leading)) {
    return apart;
  }
  const game::coop::SpeciesDesk& desk = context.lobby.species().desk();
  for (const game::coop::RosterEntry& entry : roster->players) {
    if (entry.id != self) {
      apart.others.push_back({.id = entry.id, .mapId = entry.mapId, .fighting = entry.fighting});
    }
    if (desk.apart(entry.id) && (entry.id == self || entry.id != game::coop::HostPlayerId)) {
      apart.players.push_back(entry.id == self ? game::coop::HostPlayerId : entry.id);
    }
  }
  return apart;
}

} // namespace dwe::app
