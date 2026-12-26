#include "play/session/PlayConsole.hpp"

#include <BattleAdapter.hpp>
#include <BattleCombatant.hpp>
#include <CardsAdapter.hpp>
#include <CoreError.hpp>
#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <CoreWords.hpp>
#include <DigimonTable.hpp>
#include <EvolutionAdapter.hpp>
#include <FieldFeature.hpp>
#include <FieldParts.hpp>
#include <GameSession.hpp>
#include <Inventory.hpp>
#include <InventoryAdapter.hpp>
#include <PlaceCommand.hpp>
#include <SessionFieldFacts.hpp>
#include <ShopJobAdapter.hpp>
#include <ShopJobRulesPanel.hpp>
#include <StoryAdapter.hpp>
#include <StoryGameOrders.hpp>
#include <StoryScenes.hpp>
#include <Ui.hpp>

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <format>
#include <functional>
#include <iterator>
#include <memory>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "Composition.hpp"
#include "autotest/Autotest.hpp"
#include "battle/screen/BattleScreen.hpp"
#include "battle_ground.hpp"
#include "boss_arrival_scene.hpp"
#include "care_commands.hpp"
#include "chart_requirements.hpp"
#include "coop/trades/BulkTrades.hpp"
#include "coop/world/CoopContacts.hpp"
#include "core/ui/Messages.hpp"
#include "curling/match/CurlingScreen.hpp"
#include "dev/tools/FreeExploration.hpp"
#include "field_care.hpp"
#include "field_story_props.hpp"
#include "fishing/fishing/FishingScreen.hpp"
#include "gym/training/GymScreen.hpp"
#include "inventory/field_items/FieldItemsScreen.hpp"
#include "jukebox/music/JukeboxScreen.hpp"
#include "movie_rules.hpp"
#include "partner/PartnerMenuController.hpp"
#include "partner/menu/PartnerMenu.hpp"
#include "partner_set_command.hpp"
#include "play/BattleStart.hpp"
#include "play/PlayRoutes.hpp"
#include "play/RulesetSpecies.hpp"
#include "play/session/PlayChoices.hpp"
#include "play/session/PlayHudMarks.hpp"
#include "play/session/PlayParts.hpp"
#include "play/session/PlayQueries.hpp"
#include "save/machine/SaveMachine.hpp"
#include "save_command.hpp"
#include "session_start.hpp"
#include "shop/shops/ShopHaggleScreen.hpp"
#include "story/scenes/StoryFieldLink.hpp"
#include "story/scenes/StorySceneGlue.hpp"
#include "story/text/StoryTextbox.hpp"
#include "story_map_edits.hpp"
#include "story_set_command.hpp"
#include "tournament/bracket/TournamentScheduleScreen.hpp"
#include "world_map_screen.hpp"

namespace dwe::app {

namespace {

// learn_move("<move> [place]") (partner_events.hpp): the move learned and, with a place, equipped
// there from the partner's species list.
core::Result<void> learnMove(session::BattleAdapter* battle, const session::GameSession& session,
                             const assets::DigimonTable* species, std::string_view lesson) {
  const std::size_t gap = lesson.find(' ');
  const std::string_view move = lesson.substr(0, gap);
  std::optional<std::size_t> place;
  if (gap != std::string_view::npos) {
    const std::string_view text = lesson.substr(gap + 1);
    const char* const last = text.data() + text.size();
    std::size_t value = 0;
    const std::from_chars_result read = std::from_chars(text.data(), last, value);
    if (read.ec != std::errc{} || read.ptr != last) {
      return core::fail(core::formatMessage(messages::LearnMoveUsage, lesson));
    }
    place = value;
  }
  if (battle == nullptr || move.empty()) {
    return core::fail(core::formatMessage(messages::LearnMoveUsage, lesson));
  }
  battle->moveBook().learnMove(move);
  if (!place) {
    return {};
  }
  const std::string& partner = session.partner().state().species;
  const assets::DigimonRow* row = species != nullptr ? species->find(partner) : nullptr;
  if (row == nullptr) {
    return core::fail(core::formatMessage(messages::LearnMoveNotInSpecies, partner, move));
  }
  const auto found = std::ranges::find(row->moves, std::optional<std::string>{move});
  if (found == row->moves.end()) {
    return core::fail(core::formatMessage(messages::LearnMoveNotInSpecies, partner, move));
  }
  return battle->moveBook().equip(
      session, *place, static_cast<session::MoveSlot>(std::distance(row->moves.begin(), found)));
}

} // namespace

bool PlayConsole::apply(SessionCommands& commands, Autotest* autotest,
                        const assets::DigimonTable* species) {
  bool changed = applyItemCommands(commands);
  for (const std::string& what : std::exchange(commands.storyWrites, {})) {
    writeStory(what);
  }
  applyPartnerCommands(commands, species);
  applyBattleCommands(commands, species);
  changed = applyGameCommands(commands, autotest, species) || changed;
  return changed;
}

bool PlayConsole::applyItemCommands(SessionCommands& commands) {
  const bool changed = commands.gift || commands.use;
  if (const auto gift = std::exchange(commands.gift, std::nullopt)) {
    if (auto given = parts_.hud.partnerMenu.giveItem(*gift); !given) {
      core::logWarning("{}", core::formatMessage(messages::GiveItemFailed, given.error().message));
    }
  }
  if (const auto use = std::exchange(commands.use, std::nullopt)) {
    if (auto used = parts_.hud.partnerMenu.useItem(*use); !used) {
      core::logWarning("{}", core::formatMessage(messages::UseItemFailed, used.error().message));
    }
  }
  if (const auto item = std::exchange(commands.groundDrop, std::nullopt)) {
    const game::field::Field& field = parts_.core.scene->field();
    if (!parts_.core.game.systems.raising.fieldItems->dropItem(
            field.terrain().mapId(), *item, field.actors().host().state().position,
            field.terrain().collision())) {
      core::logWarning("{}", core::formatMessage(messages::DropItemFailed, *item));
    }
  }
  if (const auto where = std::exchange(commands.warp, std::nullopt)) {
    warpTo(*where);
  }
  for (const std::string& where : std::exchange(commands.placements, {})) {
    const auto placement = placementFromText(where);
    if (!placement) {
      core::logWarning("{}", core::formatMessage(messages::PlaceFailed, placement.error().message));
    } else if (!parts_.core.scene->parts().actors.mapNpcActors.place(*placement)) {
      core::logWarning(
          "{}", core::formatMessage(messages::PlaceFailed,
                                    core::formatMessage(messages::NoNpcToPlace, placement->npc)));
    }
  }
  return changed;
}

void PlayConsole::writeStory(const std::string& what) {
  auto write = storyWriteFromText(what);
  if (write && parts_.core.game.systems.world.story == nullptr) {
    write = core::fail(std::string{messages::NoStory});
  }
  if (write && write->kind == StoryWrite::Kind::Money) {
    if (parts_.core.game.systems.raising.inventory == nullptr) {
      write = core::fail(std::string{messages::NoGame});
    } else {
      game::inventory::Inventory& bag = parts_.core.game.systems.raising.inventory->inventory();
      bag.spendMoney(bag.money());
      bag.addMoney(write->value);
    }
  } else if (write && write->kind == StoryWrite::Kind::Tally) {
    parts_.core.game.systems.world.story->setShopTally(write->value);
  } else if (write && write->kind == StoryWrite::Kind::Card) {
    auto given = parts_.core.game.systems.raising.cards != nullptr
                     ? applyCardWrite(*parts_.core.game.systems.raising.cards, *write)
                     : core::fail(std::format("card {}: the game has no cards", write->number));
    if (!given) {
      write = std::unexpected{given.error()};
    }
  } else if (write) {
    if (auto written = applyStoryWrite(parts_.core.game.systems.world.story->state(), *write);
        !written) {
      write = std::unexpected{written.error()};
    }
  }
  if (!write) {
    core::logWarning("{}", core::formatMessage(messages::StorySetFailed, write.error().message));
  }
}

void PlayConsole::applyPartnerCommands(SessionCommands& commands,
                                       const assets::DigimonTable* species) {
  session::GameSession& session = *parts_.core.game.session;
  session::BattleAdapter* battle = parts_.core.game.systems.raising.battle;
  for (const std::string& what : std::exchange(commands.partnerWrites, {})) {
    if (auto write = partnerWriteFromText(what)) {
      applyPartnerWrite(session.partner(), *write);
    } else {
      core::logWarning("{}",
                       core::formatMessage(messages::PartnerSetFailed, write.error().message));
    }
  }
  for (const std::string& lesson : std::exchange(commands.lessons, {})) {
    if (auto learned = learnMove(battle, session, species, lesson); !learned) {
      core::logWarning("{}",
                       core::formatMessage(messages::LearnMoveFailed, learned.error().message));
    }
  }
  if (!std::exchange(commands.learnAll, false)) {
    return;
  }
  if (battle == nullptr) {
    core::logWarning("{}", core::formatMessage(messages::LearnAllFailed, messages::NoBattles));
    return;
  }
  const std::vector<std::string> learned = battle->moveBook().learnAllMoves(session);
  core::logInfo("{}", core::formatMessage(messages::LearnAllDone, session.partner().state().species,
                                          learned.size()));
}

void PlayConsole::applyBattleCommands(SessionCommands& commands,
                                      const assets::DigimonTable* species) {
  BattleScreen& battle = parts_.scenes.battleScreen;
  if (const auto npcs = std::exchange(commands.battle, std::nullopt)) {
    // A co-op guest's battles run on the host (coop_battles.hpp); the console starts none here.
    if (parts_.scenes.storyScenes.battles().handsBattlesOver()) {
      core::logWarning("coop: battle(\"{}\") refused: a guest's battles run on the host", *npcs);
    } else {
      startMapBattle(battle, species, *parts_.core.scene, *npcs);
    }
  }
  if (std::exchange(commands.fight.win, false) && !battle.debug().defeatEnemies()) {
    core::logWarning("{}", core::formatMessage(messages::BattleWinFailed, messages::NoFight));
  }
  if (const auto side = std::exchange(commands.fight.timeUp, std::nullopt);
      side && !battle.debug().runOutClock(*side)) {
    core::logWarning("{}", core::formatMessage(messages::BattleTimeUpFailed, messages::NoFight));
  }
  if (std::exchange(commands.fight.lose, false) && !battle.debug().defeatPartner()) {
    core::logWarning("{}", core::formatMessage(messages::BattleLoseFailed, messages::NoFight));
  }
}

bool PlayConsole::applyGameCommands(SessionCommands& commands, Autotest* autotest,
                                    const assets::DigimonTable* species) {
  session::GameSession& session = *parts_.core.game.session;
  if (parts_.core.game.systems.world.scenes != nullptr) {
    parts_.scenes.storyScenes.update(*parts_.core.game.systems.world.scenes,
                                     parts_.scenes.battleScreen, species, *parts_.core.scene);
    parts_.scenes.storyProps.update(*parts_.core.game.systems.world.scenes);
    if (parts_.core.game.systems.world.scenes->requests().takeGameEnded()) {
      parts_.core.composition.modules().events.publish(GameEnded{});
    }
  }
  // A route reads what its scold did on its next line; anybody else sees the scold.
  bool changed = commands.care.apply(
      session, parts_.core.game.systems.raising.poopCare,
      autotest != nullptr ? std::function<bool()>{}
                          : [this] { return parts_.field.praiseScold.play(true); });
  if (std::exchange(commands.saveMachine, false)) {
    parts_.story.saveMachine.open();
  }
  if (const auto on = std::exchange(commands.modelCharacters, std::nullopt)) {
    parts_.core.scene->parts().actors.spriteStandIns.setModelCharacters(*on);
    parts_.core.ui.setSetting(ModelCharactersSetting, *on);
  }
  if (const auto course = std::exchange(commands.gym, std::nullopt)) {
    if (auto started = parts_.menus.gymScreen.start(*course); !started) {
      core::logWarning("{}", core::formatMessage(messages::GymFailed, started.error().message));
    }
  }
  // Before a queued evolve, so a script that saves and then evolves saves the form it had when it
  // asked.
  if (auto saved = commands.save.apply(session); !saved) {
    core::logWarning("{}", saved.error().message);
    // A route that saves checks what it saved: a save that did not happen is the route's failure.
    if (autotest != nullptr) {
      autotest->fail(saved.error().message);
    }
  }
  parts_.scenes.freeExploration.update();
  if (const auto evolution = std::exchange(commands.evolution, std::nullopt)) {
    changed = true;
    const std::string& form = *evolution;
    if (auto evolved = parts_.core.game.systems.raising.evolution->parts().actions.evolveByCheat(
            session, form);
        !evolved) {
      core::logWarning("{}", core::formatMessage(messages::EvolveFailed, evolved.error().message));
    } else if (!*evolved) {
      core::logWarning("{}", core::formatMessage(messages::EvolveRefused, form));
    }
  }
  return changed;
}

void PlayConsole::warpTo(std::string_view where) {
  const std::vector<std::string_view> words = core::wordsOf(where);
  std::int32_t exit = 0;
  const bool exitRead =
      words.size() < 2 ||
      std::from_chars(words[1].data(), words[1].data() + words[1].size(), exit).ec == std::errc{};
  const assets::MapTable* maps = parts_.core.scene->queries().mapTable();
  if (words.empty() || words.size() > 2 || !exitRead || exit < 0 || maps == nullptr ||
      maps->find(words[0]) == nullptr) {
    core::logWarning("{}", core::formatMessage(messages::WarpFailed,
                                               core::formatMessage(messages::WarpUsage, where)));
    return;
  }
  core::logInfo("game: warp to {} exit {}", words[0], exit);
  parts_.core.scene->field().transition().startScriptedMapChange(
      {.map = std::string{words[0]}, .exit = exit, .trigger = 0}, true);
}

} // namespace dwe::app
