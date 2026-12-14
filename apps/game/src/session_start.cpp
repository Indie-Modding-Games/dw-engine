#include "session_start.hpp"

#include <BattleAdapter.hpp>
#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <GameMode.hpp>
#include <InventoryAdapter.hpp>
#include <NewGamePlus.hpp>
#include <SaveSettings.hpp>
#include <SaveSlots.hpp>
#include <StoryAdapter.hpp>
#include <StoryScenes.hpp>

#include <chrono>
#include <cstdint>
#include <format>
#include <string>
#include <utility>

#include "core/ui/Messages.hpp"
#include "saves.hpp"

namespace dwe::app {
namespace {

std::chrono::sys_seconds wallClock() {
  return std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
}

// A new playthrough's seed when --seed gives none; the log keeps it, so a bug report's playthrough
// can be played again with --seed.
std::uint64_t newSeed() {
  return static_cast<std::uint64_t>(std::chrono::system_clock::now().time_since_epoch().count());
}

// Starts the playthrough itself: the slot's save, or a new game (AppFlow saves it to its slot).
core::Result<void> begin(session::GameSession& session, const session::GameSystems& systems,
                         const PlayStart& start, std::uint64_t seed) {
  if (start.networkSaveText) {
    auto file = game::save::parseSaveFile(*start.networkSaveText);
    if (!file)
      return std::unexpected{file.error()};
    if (auto loaded = session.saves().loadFile(*file); !loaded)
      return loaded;
    core::logInfo("coop: loaded the host's shared save in memory");
    return {};
  }
  if (start.load) {
    if (auto loaded = session.saves().load(*start.load, start.backup); !loaded) {
      return loaded;
    }
    core::logInfo("{}", core::formatMessage(messages::SessionLoaded,
                                            start.backup ? game::save::slotBackupName(*start.load)
                                                         : game::save::slotFileName(*start.load)));
    return {};
  }
  const session::NewGameChoice choice = start.choice.value_or(session::NewGameChoice{});
  if (auto started = start.carryFrom
                         ? session::startNewGamePlus(session, systems, *start.carryFrom, choice)
                         : session.startNewGame(choice);
      !started) {
    return started;
  }
  core::logInfo("{}", core::formatMessage(messages::SessionStarted, seed));
  return {};
}

// The ruleset a game plays with: a loaded game's is the one its save records, so the systems that
// build their tables once (the partner's species, the evolution's tables) build them for it; a new
// game's is the one the new game's rules screen chose, else the command line's.
std::string rulesetFor(const assets::VirtualFileSystem& files, const Options& options,
                       const PlayStart& play, game::save::SaveStorage* storage) {
  if (play.networkSaveText) {
    if (auto file = game::save::parseSaveFile(*play.networkSaveText);
        file && !file->header.rulesetId.empty()) {
      return file->header.rulesetId;
    }
    return options.ruleset;
  }
  if (play.load && storage != nullptr) {
    if (auto settings = game::save::loadSaveSettings(files)) {
      const game::save::SaveSlots slots{*storage, *settings};
      auto file = play.backup ? slots.loadBackup(*play.load) : slots.load(*play.load);
      if (file && !file->header.rulesetId.empty()) {
        return file->header.rulesetId;
      }
    }
    return options.ruleset;
  }
  return play.rulesetId.value_or(options.ruleset);
}

// A playthrough played without saving has no slot, so an older one of those left autosaves whose
// summary names no manual slot. Starting another without saving drops them: playing without saving
// leaves no autosave behind. Autosaves that name a manual slot are left to it (erasing that slot
// erases them, SaveSlots::erase).
void eraseAutosavesWithoutSlot(const assets::VirtualFileSystem& files, const Options& options,
                               bool keepsSaves) {
  if (!keepsSaves && !options.saves) {
    return;
  }
  const auto folder = savesFolder(options);
  if (!folder) {
    return;
  }
  const auto settings = game::save::loadSaveSettings(files);
  if (!settings) {
    return;
  }
  game::save::DiskSaveStorage storage{*folder};
  game::save::SaveSlots slots{storage, *settings};
  for (const game::save::SlotInfo& info : slots.list()) {
    if (info.slot.kind != game::save::SlotKind::Autosave || !info.header ||
        !info.header->summary.slot.empty()) {
      continue;
    }
    if (auto erased = slots.erase(info.slot); !erased) {
      core::logWarning("saves: could not drop the autosave without a slot: {}",
                       erased.error().message);
    }
  }
}

} // namespace

void reportSaveFallbacks(const GameStart& game, modules::LoadReport& report) {
  const session::GameSession& session = *game.session;
  if (const auto& standIn = session.partner().standingInFor()) {
    report.add(
        modules::Reference::PartnerSpecies, standIn->species,
        std::format("not installed; the partner plays as {}", session.partner().state().species));
  }
  if (game.systems.raising.inventory == nullptr) {
    return;
  }
  for (const auto& stack : game.systems.raising.inventory->itemsSetAside()) {
    report.add(modules::Reference::SaveData, std::format("item {}", stack.item),
               std::format("no pack has it: {} kept out of the bag", stack.count));
  }
}

std::unique_ptr<game::save::DiskSaveStorage> saveStorageFor(const Options& options,
                                                            bool keepsSaves) {
  if (!keepsSaves && !options.saves) {
    return nullptr;
  }
  auto folder = savesFolder(options);
  if (!folder) {
    core::logWarning("{}", core::formatMessage(messages::SessionNoSaves, folder.error().message));
    return nullptr;
  }
  return std::make_unique<game::save::DiskSaveStorage>(std::move(*folder));
}

core::Result<GameStart> startGame(const assets::VirtualFileSystem& files, const Options& options,
                                  bool keepsSaves, const PlayStart& play, audio::Audio* sound) {
  // A game played without saving has no slots: its autosaves and saves are dropped.
  if (play.withoutSaving) {
    eraseAutosavesWithoutSlot(files, options, keepsSaves);
  }
  // A co-op guest's game has no slots either: it never writes the guest's saves.
  GameStart start{.storage = (play.withoutSaving || play.coopGuest())
                                 ? nullptr
                                 : saveStorageFor(options, keepsSaves),
                  .session = nullptr,
                  .systems = session::createGameSystems(files)};
  start.systems.world.story->setStoryStage(options.storyStage);
  if (start.systems.world.scenes != nullptr) {
    start.systems.world.scenes->setup().setNewGameChain(options.newGameChain);
  }
  const std::uint64_t seed = options.seed ? *options.seed : newSeed();
  auto session = session::GameSession::create(
      {.files = &files,
       .rulesetId = rulesetFor(files, options, play, start.storage.get()),
       .rules = std::nullopt,
       .modeId = play.modeId.value_or(std::string{game::modes::DefaultMode}),
       .randomizer = play.randomizer.value_or(game::randomizer::RunSettings{}),
       .battle = play.battle.value_or(std::string{game::modes::DefaultBattle}),
       .species = nullptr,
       .seed = seed,
       .storage = start.storage.get(),
       .gameVersion = DWE_GAME_VERSION,
       .wallClock = wallClock,
       .sound = sound,
       .systems = std::move(start.systems.systems)});
  if (!session) {
    return core::fail(core::formatMessage(messages::SessionFailed, session.error().message));
  }
  start.session = std::move(*session);
  if (auto begun = begin(*start.session, start.systems, play, seed); !begun) {
    return core::fail(core::formatMessage(messages::SessionFailed, begun.error().message));
  }

  if (options.battle) {
    (void)start.session->rules().setBattleSystem(*options.battle);
  }
  if (options.clockSpeed) {
    start.session->clock().setSpeed(*options.clockSpeed);
  }
  if (start.systems.raising.battle != nullptr) {
    start.systems.raising.battle->useOriginalRolls(options.originalRolls);
  }
  return start;
}

} // namespace dwe::app
