#include "session_start.hpp"

#include <BattleAdapter.hpp>
#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <GameMode.hpp>
#include <InventoryAdapter.hpp>
#include <NewGamePlus.hpp>
#include <SaveSettings.hpp>
#include <SaveSlots.hpp>
#include <SessionPackRecord.hpp>
#include <StoryAdapter.hpp>
#include <StoryScenes.hpp>

#include <chrono>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <utility>
#include <vector>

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

std::string namesOf(const std::vector<std::string>& packs) {
  std::string names;
  for (const std::string& pack : packs) {
    names += names.empty() ? pack : ", " + pack;
  }
  return names;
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

// The save a game starts from: a co-op guest's, from the host, or the one in its slot. Nothing for
// a new game and for a save that does not read.
std::optional<game::save::SaveFile> savedGame(const assets::VirtualFileSystem& files,
                                              const PlayStart& play,
                                              game::save::SaveStorage* storage) {
  const auto kept = [](auto file) {
    return file ? std::optional{std::move(*file)} : std::optional<game::save::SaveFile>{};
  };
  if (play.networkSaveText) {
    return kept(game::save::parseSaveFile(*play.networkSaveText));
  }
  if (!play.load || storage == nullptr) {
    return std::nullopt;
  }
  const auto settings = game::save::loadSaveSettings(files);
  if (!settings) {
    return std::nullopt;
  }
  const game::save::SaveSlots slots{*storage, *settings};
  return kept(play.backup ? slots.loadBackup(*play.load) : slots.load(*play.load));
}

// The ruleset a game plays with: a loaded game's is the one its save records, so the systems that
// build their tables once (the partner's species, the evolution's tables) build them for it; a new
// game's is the one the new game's rules screen chose, else the command line's.
std::string rulesetFor(const assets::VirtualFileSystem& files, const Options& options,
                       const PlayStart& play, game::save::SaveStorage* storage) {
  if (play.networkSaveText || (play.load && storage != nullptr)) {
    const auto file = savedGame(files, play, storage);
    return file && !file->header.rulesetId.empty() ? file->header.rulesetId : options.ruleset;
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
        !info.header->summary.slot.empty() || game::save::isRecoveryPoint(*info.header)) {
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

std::shared_ptr<const assets::VirtualFileSystem> saveContent(const assets::VirtualFileSystem& files,
                                                             const Options& options,
                                                             bool keepsSaves,
                                                             const PlayStart& play) {
  if (!options.savePacks) {
    return nullptr;
  }
  const auto storage = saveStorageFor(options, keepsSaves);
  const auto file = savedGame(files, play, storage.get());
  if (!file) {
    return nullptr;
  }
  const std::vector<std::string> off = session::packsUnknownTo(*file, files);
  if (off.empty()) {
    return nullptr;
  }
  const auto from = std::chrono::steady_clock::now();
  auto own = std::make_shared<const assets::VirtualFileSystem>(files.without(off));
  const std::chrono::duration<double, std::milli> took = std::chrono::steady_clock::now() - from;
  core::logInfo("game: the save plays without {} ({:.1f} ms)", namesOf(off), took.count());
  return own;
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
