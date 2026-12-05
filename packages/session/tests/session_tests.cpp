#include <AssetsNewGameStats.hpp>
#include <CatalogCache.hpp>
#include <FileSystem.hpp>
#include <GameClock.hpp>
#include <GameSession.hpp>
#include <PartnerEvents.hpp>
#include <PartnerState.hpp>
#include <PartnerView.hpp>
#include <SaveFile.hpp>
#include <SaveSlots.hpp>
#include <SaveStorage.hpp>
#include <SessionActivities.hpp>
#include <SessionSlotNames.hpp>
#include <TestSupportUserAssets.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>
#include <vector>

#include "session_fixture.hpp"

using dwe::game::partner::Condition;
using dwe::game::partner::EventKind;
using dwe::game::partner::LifePhase;
using dwe::game::partner::PartnerEvent;
using dwe::game::partner::PartnerState;
using dwe::game::partner::Stat;
using dwe::game::save::AutosaveReason;
using dwe::game::save::MemorySaveStorage;
using dwe::game::save::SaveFile;
using dwe::game::save::SlotId;
using dwe::game::save::SlotKind;
using dwe::session::Autosave;
using dwe::session::GameSession;
using dwe::session::manualSlotFromName;
using dwe::session::slotFromName;
using dwe::session::slotName;
using dwe::session::summaryFromSections;
using dwe::session::testing::careFor;
using dwe::session::testing::errorOf;
using dwe::session::testing::newGame;
using dwe::session::testing::SixtyGameHoursPerSecond;
using dwe::session::testing::TestPacks;
using dwe::session::testing::Tick;

namespace {

constexpr double SecondsPerGameDay = 24.0;
constexpr std::int32_t RaisedDays = 2;
constexpr std::int32_t ContinuedDays = 1;

// The save file of a session, written and read back as the disk would keep it.
SaveFile throughText(const SaveFile& file) {
  const auto text = dwe::game::save::writeSaveFile(file);
  REQUIRE_MESSAGE(text.has_value(), errorOf(text));
  auto parsed = dwe::game::save::parseSaveFile(*text);
  REQUIRE_MESSAGE(parsed.has_value(), errorOf(parsed));
  return *parsed;
}

// The text of a session's save sections, with the header of `header`, to compare two playthroughs.
std::string sectionsText(const GameSession& session, const SaveFile& header) {
  auto file = session.saves().saveFile();
  REQUIRE_MESSAGE(file.has_value(), errorOf(file));
  file->header = header.header;
  const auto text = dwe::game::save::writeSaveFile(*file);
  REQUIRE_MESSAGE(text.has_value(), errorOf(text));
  return *text;
}

// Plays game time until the partner gets sleepy, and returns the autosaves written meanwhile.
std::vector<Autosave> playUntilSleepy(GameSession& session) {
  std::vector<Autosave> autosaves;
  const auto ticks = static_cast<std::int64_t>(SecondsPerGameDay / Tick);
  for (std::int64_t step = 0; step < ticks && !session.partner().canSleep(); ++step) {
    session.tick(Tick);
    if (const std::optional<Autosave> autosave = session.autosave().takeAutosaved()) {
      autosaves.push_back(*autosave);
    }
  }
  return autosaves;
}

// Plays game time without tending the partner, and returns the autosaves written meanwhile.
std::vector<Autosave> play(GameSession& session, double realSeconds) {
  std::vector<Autosave> autosaves;
  const auto ticks = static_cast<std::int64_t>(realSeconds / Tick);
  for (std::int64_t step = 0; step < ticks; ++step) {
    session.tick(Tick);
    if (const std::optional<Autosave> autosave = session.autosave().takeAutosaved()) {
      autosaves.push_back(*autosave);
    }
  }
  return autosaves;
}

// Ticks until the session writes its pending autosave, for at most a few seconds past the
// coalescing window.
std::optional<Autosave> waitForAutosave(GameSession& session) {
  constexpr double MaxWaitSeconds = 3.0;
  const auto ticks = static_cast<std::int64_t>(MaxWaitSeconds / Tick);
  for (std::int64_t step = 0; step < ticks; ++step) {
    session.tick(Tick);
    if (std::optional<Autosave> autosave = session.autosave().takeAutosaved()) {
      return autosave;
    }
  }
  return std::nullopt;
}

// Asks for a map change's autosave and ticks until the session writes (or skips) it.
std::optional<Autosave> autosaveNow(GameSession& session) {
  session.autosave().requestAutosave(AutosaveReason::MapChange);
  return waitForAutosave(session);
}

// The save in a slot of `storage`, as the slot list reads it.
dwe::game::save::SlotInfo slotIn(const GameSession& session, SlotId slot) {
  REQUIRE(session.saves().slots() != nullptr);
  return session.saves().slots()->info(slot);
}

// Whether `storage` holds any autosave_NN.yaml: the autosave writes the playthrough's own slot.
bool anyOldAutosave(const MemorySaveStorage& storage) {
  for (std::int32_t index = 1; index <= dwe::game::save::MaxSlots; ++index) {
    if (storage.read(dwe::game::save::slotFileName({.kind = SlotKind::Autosave, .index = index}))
            .value()
            .has_value()) {
      return true;
    }
  }
  return false;
}

// Leaves the partner almost no life left, starving and unrelieved, so that it dies soon.
void makePartnerDie(GameSession& session) {
  PartnerState dying = session.partner().state();
  dying.life.remainingLifetime = 1;
  dying.hunger.foodLevel = 1'000'000;
  dying.toilet.poopLevel = 1'000'000;
  REQUIRE(session.partner().restore(dying).has_value());
}

bool savedFor(const std::vector<Autosave>& autosaves, AutosaveReason reason) {
  return std::ranges::any_of(autosaves, [&](const Autosave& autosave) {
    return std::ranges::contains(autosave.reasons, reason);
  });
}

bool has(const std::vector<PartnerEvent>& events, EventKind kind) {
  return std::ranges::any_of(events, [&](const PartnerEvent& event) { return event.kind == kind; });
}

} // namespace

TEST_CASE("a new game starts the partner, the tamer and the clock from the new_game section") {
  const TestPacks packs;
  MemorySaveStorage storage;
  const auto session = newGame(packs, &storage);
  CHECK(session->playing());
  const PartnerState& partner = session->partner().state();
  // main.c: main starts a new game with the partner of id 3.
  CHECK(partner.species == session->rules().sessionRules().newGame.partner);
  CHECK(partner.species == "agum");
  CHECK(partner.stats.base[Stat::Hp] == session->rules().sessionRules().newGame.stats[Stat::Hp]);
  CHECK(partner.stats.currentHp == partner.stats.base[Stat::Hp]);
  CHECK(session->progress().tamer().level == 0);
  // main_menu.c: initializeDefaultSavegame starts the day at 8:00.
  CHECK(session->clock().time().hour == session->clock().rules().start.hour);
  CHECK(session->clock().elapsedFrames() ==
        dwe::ruleset::GameClock{session->clock().rules()}.elapsedFrames());
  CHECK_FALSE(session->field().savedPlace().has_value());
}

TEST_CASE(
    "a new game takes the partner's stats from what the new-game script sets, when the packs have it") {
  // dg 193: SET_STAT for the partner's type, or the run for any other; new_game.stats only without
  // the document.
  const TestPacks packs{{{"data/new_game_stats.yaml", R"(script: 193
at: 2328
partners:
- digimon: "agum"
  stats: {offense: 11, defense: 12, speed: 13, brains: 14, max_hp: 150, max_mp: 160, hp: 140, mp: 130}
others: {offense: 1, defense: 2, speed: 3, brains: 4, max_hp: 50, max_mp: 60, hp: 50, mp: 60}
)"}}};
  MemorySaveStorage storage;
  const auto session = newGame(packs, &storage);
  const PartnerState& partner = session->partner().state();
  CHECK(partner.species == "agum");
  CHECK(partner.stats.base[Stat::Offense] == 11);
  CHECK(partner.stats.base[Stat::Defense] == 12);
  CHECK(partner.stats.base[Stat::Speed] == 13);
  CHECK(partner.stats.base[Stat::Brain] == 14);
  CHECK(partner.stats.base[Stat::Hp] == 150);
  CHECK(partner.stats.base[Stat::Mp] == 160);
  CHECK(partner.stats.currentHp == 140);
  CHECK(partner.stats.currentMp == 130);

  const TestPacks broken{{{"data/new_game_stats.yaml", "script: 193\n"}}};
  CHECK_FALSE(GameSession::create({.files = &broken.files(),
                                   .rulesetId = "original",
                                   .rules = std::nullopt,
                                   .species = dwe::session::testing::madeUpTable(),
                                   .seed = 7,
                                   .storage = nullptr,
                                   .gameVersion = "test",
                                   .wallClock = [] { return dwe::session::testing::SaveDate; },
                                   .systems = {}})
                  .has_value());
}

// Runs only when DWE_CONTENT names a content folder (packages/tooling/dev.sh mounts it).
TEST_CASE(
    "the user's disc, extracted: the partner starts with the stats the new-game script sets") {
  const std::optional<std::filesystem::path> mountedFolder = dwe::test_support::userContent();
  if (!mountedFolder) {
    MESSAGE("DWE_CONTENT is not set: skipping the new game's stats on extracted content");
    return;
  }
  const std::filesystem::path& folder = *mountedFolder;
  const dwe::assets::DiskFileSystem disk;
  std::vector<dwe::assets::PackLocation> locations{
      dwe::assets::PackLocation{.fileSystem = &disk,
                                .root = folder / "base",
                                .fillsGaps = false,
                                .origin = dwe::assets::PackOrigin::Engine},
      dwe::assets::PackLocation{.fileSystem = &disk,
                                .root = DWE_GAME_PACK,
                                .fillsGaps = false,
                                .origin = dwe::assets::PackOrigin::Engine}};
  // The disc species' tables, as the game makes them from their folders.
  const auto species = dwe::assets::addCatalogPack(locations);
  REQUIRE_MESSAGE(species.has_value(), errorOf(species));
  auto files = dwe::assets::VirtualFileSystem::mount(locations);
  REQUIRE_MESSAGE(files.has_value(), errorOf(files));
  const auto table = dwe::assets::loadNewGameStats(*files);
  REQUIRE_MESSAGE(table.has_value(), errorOf(table));
  if (!table->has_value()) {
    MESSAGE(
        "the extracted base pack has no data/new_game_stats (extracted before dwx wrote it): skipping");
    return;
  }
  auto session = GameSession::create({.files = &*files,
                                      .rulesetId = "original",
                                      .rules = std::nullopt,
                                      .species = nullptr,
                                      .seed = 7,
                                      .storage = nullptr,
                                      .gameVersion = "test",
                                      .wallClock = [] { return dwe::session::testing::SaveDate; },
                                      .systems = {}});
  REQUIRE_MESSAGE(session.has_value(), errorOf(session));
  const auto started = (*session)->startNewGame();
  REQUIRE_MESSAGE(started.has_value(), errorOf(started));
  const PartnerState& partner = (*session)->partner().state();
  // The script asks about the partner a new game starts with (main.c: main, initializePartner(3)).
  REQUIRE((*table)->partners.size() == 1);
  CHECK((*table)->partners.front().digimon == partner.species);
  const dwe::assets::StartingStats& set = (*table)->statsOf(partner.species);
  CHECK(partner.stats.base[Stat::Hp] == set.maxHp);
  CHECK(partner.stats.base[Stat::Brain] == set.brains);
  // It starts with HP and MP full.
  CHECK(partner.stats.currentHp == partner.stats.base[Stat::Hp]);
  CHECK(partner.stats.currentMp == partner.stats.base[Stat::Mp]);
}

TEST_CASE("the same seed plays the same partner; a new game starts it again") {
  const TestPacks packs;
  const auto first = newGame(packs, nullptr, 11);
  const auto second = newGame(packs, nullptr, 11);
  first->clock().setSpeed(SixtyGameHoursPerSecond);
  second->clock().setSpeed(SixtyGameHoursPerSecond);
  careFor(*first, SecondsPerGameDay);
  careFor(*second, SecondsPerGameDay);
  CHECK(first->partner().state() == second->partner().state());
  CHECK(first->partner().randomState() == second->partner().randomState());

  REQUIRE(first->startNewGame().has_value());
  const auto fresh = newGame(packs, nullptr, 11);
  CHECK(first->partner().state() == fresh->partner().state());
  CHECK(first->clock().elapsedFrames() == fresh->clock().elapsedFrames());
  CHECK(first->clock().speed() == doctest::Approx(SixtyGameHoursPerSecond));
}

TEST_CASE(
    "a partner raised for days at fast-forward, saved and loaded, goes on as the one it was saved from") {
  const TestPacks packs;
  MemorySaveStorage storage;
  const auto raised = newGame(packs, &storage);
  raised->clock().setSpeed(SixtyGameHoursPerSecond);
  careFor(*raised, RaisedDays * SecondsPerGameDay);
  REQUIRE(raised->partner().alive());
  CHECK(raised->partner().state().life.age >= RaisedDays);

  const auto saved = raised->saves().saveFile();
  REQUIRE_MESSAGE(saved.has_value(), errorOf(saved));
  // Another seed: everything the loaded game plays comes from the save.
  MemorySaveStorage otherStorage;
  const auto loaded = newGame(packs, &otherStorage, 99);
  loaded->clock().setSpeed(SixtyGameHoursPerSecond);
  const auto read = loaded->saves().loadFile(throughText(*saved));
  REQUIRE_MESSAGE(read.has_value(), errorOf(read));
  CHECK(loaded->partner().state() == raised->partner().state());
  CHECK(loaded->partner().randomState() == raised->partner().randomState());
  CHECK(loaded->clock().elapsedFrames() == raised->clock().elapsedFrames());
  CHECK(loaded->clock().pendingFrames() == doctest::Approx(raised->clock().pendingFrames()));
  CHECK(loaded->progress().tamer() == raised->progress().tamer());

  careFor(*raised, ContinuedDays * SecondsPerGameDay);
  careFor(*loaded, ContinuedDays * SecondsPerGameDay);
  CHECK(loaded->partner().state() == raised->partner().state());
  CHECK(loaded->clock().time() == raised->clock().time());
  CHECK(sectionsText(*loaded, *saved) == sectionsText(*raised, *saved));
}

TEST_CASE("a game saved to a slot loads from it") {
  const TestPacks packs;
  MemorySaveStorage storage;
  const auto session = newGame(packs, &storage);
  // A new game saves to the slot chosen first, as from the title, so its autosaves go there too.
  const SlotId slot{.kind = SlotKind::Manual, .index = 2};
  REQUIRE(session->saves().save(slot).has_value());
  session->clock().setSpeed(SixtyGameHoursPerSecond);
  careFor(*session, SecondsPerGameDay);
  const auto saved = session->saves().save(slot);
  REQUIRE_MESSAGE(saved.has_value(), errorOf(saved));
  REQUIRE(storage.read("slot_02.yaml").value().has_value());

  CHECK(session->saves().homeSlot() == slot);

  const auto loaded = newGame(packs, &storage, 3);
  CHECK_FALSE(loaded->saves().homeSlot().has_value());
  const auto read = loaded->saves().load(slot);
  REQUIRE_MESSAGE(read.has_value(), errorOf(read));
  CHECK(loaded->partner().state() == session->partner().state());
  CHECK(loaded->saves().homeSlot() == slot);
  // The playthrough is the same one, which a save in the game checks its slot against.
  CHECK(loaded->saves().playthroughStarted() == session->saves().playthroughStarted());
  REQUIRE(loaded->saves().slots() != nullptr);
  CHECK(loaded->saves().slots()->list().front().state == dwe::game::save::SlotInfo::State::Empty);
  const auto file = loaded->saves().saveFile();
  REQUIRE_MESSAGE(file.has_value(), errorOf(file));
  CHECK(file->header.summary.slot == "slot_02");
  CHECK(file->header.summary.species == session->partner().state().species);
  CHECK_FALSE(file->header.summary.species.empty());
  CHECK_FALSE(loaded->saves().load({.kind = SlotKind::Manual, .index = 5}).has_value());

  // A second save keeps the first as the backup, which a damaged slot loads from.
  REQUIRE(session->saves().save(slot).has_value());
  storage.put("slot_02.yaml", "format: dwe-save\n");
  const auto restored = newGame(packs, &storage, 4);
  CHECK_FALSE(restored->saves().load(slot).has_value());
  const auto fromBackup = restored->saves().load(slot, true);
  REQUIRE_MESSAGE(fromBackup.has_value(), errorOf(fromBackup));
  CHECK(restored->saves().homeSlot() == slot);
  CHECK(errorOf(restored->saves().load({.kind = SlotKind::Manual, .index = 1}, true))
            .contains("slot_01.yaml.bak"));

  const auto unsaved = newGame(packs, nullptr);
  CHECK_FALSE(unsaved->saves().save(slot).has_value());
}

TEST_CASE("names in any alphabet come back from a save as they were typed") {
  const TestPacks packs;
  MemorySaveStorage storage;
  const SlotId slot{.kind = SlotKind::Manual, .index = 3};
  const std::array<dwe::session::PlayerNames, 4> names{{
      {.tamer = "Ёлка", .partner = "Ящер"},
      {.tamer = "ゆうき", .partner = "コロモン"},
      {.tamer = "민준", .partner = "아구몬"},
      {.tamer = "小明", .partner = "Zoë: \"#1\""},
  }};
  for (const dwe::session::PlayerNames& typed : names) {
    const auto session = newGame(packs, &storage);
    session->progress().setNames(typed);
    const auto saved = session->saves().save(slot);
    REQUIRE_MESSAGE(saved.has_value(), errorOf(saved));
    const auto loaded = newGame(packs, &storage, 5);
    const auto read = loaded->saves().load(slot);
    REQUIRE_MESSAGE(read.has_value(), errorOf(read));
    CHECK(loaded->progress().names().tamer == typed.tamer);
    CHECK(loaded->progress().names().partner == typed.partner);
  }
}

TEST_CASE("the partner going to sleep autosaves") {
  const TestPacks packs;
  MemorySaveStorage storage;
  const auto session = newGame(packs, &storage);
  session->clock().setSpeed(SixtyGameHoursPerSecond);
  const std::vector<Autosave> before = playUntilSleepy(*session);
  REQUIRE(session->partner().canSleep());
  CHECK_FALSE(savedFor(before, AutosaveReason::PartnerSleep));

  const auto slept = session->activities().sleep({});
  REQUIRE_MESSAGE(slept.has_value(), errorOf(slept));
  CHECK(has(session->care().takePartnerEvents(), EventKind::Slept));
  // The autosave waits out the coalescing window, so that the new day the sleep brings joins it.
  const std::optional<Autosave> autosave = waitForAutosave(*session);
  if (!autosave) {
    FAIL("no autosave");
    return;
  }
  CHECK(std::ranges::contains(autosave->reasons, AutosaveReason::PartnerSleep));
  // A new game with no slot yet autosaves to the first empty one, which becomes its slot.
  const SlotId first{.kind = SlotKind::Manual, .index = 1};
  CHECK(autosave->slot == first);
  CHECK(session->saves().homeSlot() == first);
  CHECK_FALSE(anyOldAutosave(storage));

  // The autosave is a save like any other.
  const auto loaded = newGame(packs, &storage, 5);
  const auto read = loaded->saves().load(first);
  REQUIRE_MESSAGE(read.has_value(), errorOf(read));
  CHECK(loaded->partner().state() == session->partner().state());
}

TEST_CASE("an autosave writes the slot the game was loaded from, keeping a backup") {
  const TestPacks packs;
  MemorySaveStorage storage;
  const SlotId second{.kind = SlotKind::Manual, .index = 2};
  REQUIRE(newGame(packs, &storage)->saves().save(second).has_value());

  const auto loaded = newGame(packs, &storage, 5);
  REQUIRE(loaded->saves().load(second).has_value());
  const std::optional<Autosave> autosave = autosaveNow(*loaded);
  REQUIRE(autosave.has_value());
  CHECK(autosave->slot == second);
  CHECK(loaded->saves().homeSlot() == second);
  const auto written = loaded->saves().slots()->load(second);
  REQUIRE_MESSAGE(written.has_value(), errorOf(written));
  CHECK(written->header.autosaveReasons == std::vector<std::string>{"map_change"});
  // The save it replaced stays as the slot's backup, as for any save.
  const auto backup = loaded->saves().slots()->loadBackup(second);
  REQUIRE_MESSAGE(backup.has_value(), errorOf(backup));
  CHECK(backup->header.autosaveReasons.empty());
  CHECK(slotIn(*loaded, {.kind = SlotKind::Manual, .index = 1}).state ==
        dwe::game::save::SlotInfo::State::Empty);
  CHECK_FALSE(anyOldAutosave(storage));
}

TEST_CASE("a save by hand to another slot moves the next autosave there") {
  const TestPacks packs;
  MemorySaveStorage storage;
  const SlotId second{.kind = SlotKind::Manual, .index = 2};
  const SlotId third{.kind = SlotKind::Manual, .index = 3};
  const auto session = newGame(packs, &storage);
  REQUIRE(session->saves().save(second).has_value());
  REQUIRE(session->saves().save(third).has_value());
  const std::string inSecond = storage.read("slot_02.yaml").value().value_or("");
  const std::optional<Autosave> autosave = autosaveNow(*session);
  REQUIRE(autosave.has_value());
  CHECK(autosave->slot == third);
  CHECK(session->saves().slots()->load(third).value().header.autosaveReasons ==
        std::vector<std::string>{"map_change"});
  CHECK(storage.read("slot_02.yaml").value().value_or("") == inSecond);
}

TEST_CASE("an autosave never writes over another game's slot") {
  const TestPacks packs;
  MemorySaveStorage storage;
  const auto session = newGame(packs, &storage);
  // Another playthrough in slot 1, started at another time.
  SaveFile other = session->saves().saveFile().value();
  other.header.created += std::chrono::hours{1};
  other.header.label = "other";
  storage.put("slot_01.yaml", dwe::game::save::writeSaveFile(other).value());

  // The new game's first autosave goes to the first empty slot.
  std::optional<Autosave> autosave = autosaveNow(*session);
  REQUIRE(autosave.has_value());
  CHECK(autosave->slot == SlotId{.kind = SlotKind::Manual, .index = 2});
  CHECK(
      session->saves().slots()->load({.kind = SlotKind::Manual, .index = 1}).value().header.label ==
      "other");

  // The playthrough's slot taken by another game since: the autosave moves to an empty slot.
  storage.put("slot_02.yaml", dwe::game::save::writeSaveFile(other).value());
  autosave = autosaveNow(*session);
  REQUIRE(autosave.has_value());
  CHECK(autosave->slot == SlotId{.kind = SlotKind::Manual, .index = 3});
  CHECK(session->saves().homeSlot() == SlotId{.kind = SlotKind::Manual, .index = 3});

  // Every slot holds another game: the autosave is skipped, and says so, until the player saves.
  for (std::int32_t index = 1; index <= 15; ++index) {
    storage.put(dwe::game::save::slotFileName({.kind = SlotKind::Manual, .index = index}),
                dwe::game::save::writeSaveFile(other).value());
  }
  const std::uint64_t saves = session->saves().savesWritten();
  autosave = autosaveNow(*session);
  REQUIRE(autosave.has_value());
  CHECK_FALSE(autosave->slot.has_value());
  CHECK(autosave->reasons == std::vector<AutosaveReason>{AutosaveReason::MapChange});
  CHECK(session->autosave().autosavesSkipped() == 1);
  CHECK(session->saves().savesWritten() == saves);
  CHECK_FALSE(anyOldAutosave(storage));
}

TEST_CASE("the autosave option off writes nothing; saves by hand are unchanged") {
  const TestPacks packs;
  MemorySaveStorage storage;
  const auto session = newGame(packs, &storage);
  CHECK(session->autosave().autosaveEnabled());
  session->autosave().setAutosaveEnabled(false);
  CHECK_FALSE(session->autosave().autosaveEnabled());
  CHECK_FALSE(autosaveNow(*session).has_value());
  CHECK(session->saves().savesWritten() == 0);
  CHECK(slotIn(*session, {.kind = SlotKind::Manual, .index = 1}).state ==
        dwe::game::save::SlotInfo::State::Empty);
  REQUIRE(session->saves().save({.kind = SlotKind::Manual, .index = 4}).has_value());
  CHECK(session->saves().savesWritten() == 1);

  session->autosave().setAutosaveEnabled(true);
  const std::optional<Autosave> autosave = autosaveNow(*session);
  REQUIRE(autosave.has_value());
  CHECK(autosave->slot == SlotId{.kind = SlotKind::Manual, .index = 4});
}

TEST_CASE("an old autosave still loads and goes on saving to its playthrough's slot") {
  const TestPacks packs;
  MemorySaveStorage storage;
  const auto session = newGame(packs, &storage);
  const SlotId third{.kind = SlotKind::Manual, .index = 3};
  REQUIRE(session->saves().save(third).has_value());
  // An autosave file of an older game, which named its playthrough's slot.
  storage.put("autosave_02.yaml", storage.read("slot_03.yaml").value().value_or(""));
  const SlotId old{.kind = SlotKind::Autosave, .index = 2};

  const auto loaded = newGame(packs, &storage, 5);
  REQUIRE(loaded->saves().load(old).has_value());
  CHECK(loaded->saves().homeSlot() == third);
  const std::optional<Autosave> autosave = autosaveNow(*loaded);
  REQUIRE(autosave.has_value());
  CHECK(autosave->slot == third);
  // The old autosave is never written again.
  CHECK_FALSE(loaded->saves().save(old).has_value());
  CHECK(storage.read("autosave_02.yaml.bak").value() == std::nullopt);

  // A new game has no slot until it is saved or autosaved; a failed save does not move it.
  const auto fresh = newGame(packs, &storage, 7);
  CHECK_FALSE(fresh->saves().homeSlot().has_value());
  CHECK(fresh->saves().saveFile().value().header.summary.slot.empty());
  CHECK_FALSE(fresh->saves().save({.kind = SlotKind::Manual, .index = 99}).has_value());
  CHECK_FALSE(fresh->saves().homeSlot().has_value());
}

TEST_CASE("a save from before the summary gets one from its sections") {
  const TestPacks packs;
  const auto session = newGame(packs, nullptr);
  SaveFile file = session->saves().saveFile().value();
  file.header.summary = {};
  dwe::core::YamlNode field = dwe::core::YamlNode::mapping();
  field.set("map", dwe::core::YamlNode::scalar("base:map_01"));
  file.sections.at("field").state = field;

  const dwe::game::save::SaveSummary summary = summaryFromSections(throughText(file));
  CHECK(summary.species == session->partner().state().species);
  CHECK(summary.map == "base:map_01");
  CHECK(summary.slot.empty());

  // A section missing or of another shape gives an empty text, never an error.
  file.sections.erase("partner");
  file.sections.at("field").state = dwe::core::YamlNode::sequence();
  CHECK(summaryFromSections(file) == dwe::game::save::SaveSummary{.slot = "",
                                                                  .tamer = "",
                                                                  .species = "",
                                                                  .nickname = "",
                                                                  .map = "",
                                                                  .mode = "folder",
                                                                  .randomizer = ""});
}

TEST_CASE("a finished game saves where it continues and loads finished until a story save") {
  // main_menu.c: gameClearSave sets MAIN_STATE 2 and CURRENT_SCREEN getFileCityTopMap, keeping the
  // player's position; writeSavegame and loadSavegame keep MAIN_STATE; openSaveMachine sets 1.
  const TestPacks packs;
  const auto session = newGame(packs, nullptr);
  SaveFile placed = session->saves().saveFile().value();
  dwe::core::YamlNode field = dwe::core::YamlNode::mapping();
  field.set("map", dwe::core::YamlNode::scalar("tend"));
  dwe::core::YamlNode position = dwe::core::YamlNode::sequence();
  for (const char* axis : {"1", "2", "3"}) {
    position.append(dwe::core::YamlNode::scalar(axis));
  }
  field.set("position", position);
  field.set("yaw", dwe::core::YamlNode::scalar("0.5"));
  placed.sections.at("field").state = field;
  REQUIRE(session->saves().loadFile(throughText(placed)));
  CHECK_FALSE(session->progress().gameCleared());

  session->progress().markGameCleared("fila");
  const SaveFile finished = throughText(session->saves().saveFile().value());
  CHECK(finished.header.summary.map == "fila");
  const auto loaded = newGame(packs, nullptr, 99);
  REQUIRE(loaded->saves().loadFile(finished));
  CHECK(loaded->progress().gameCleared());
  REQUIRE(loaded->field().savedPlace().has_value());
  CHECK(loaded->field().savedPlace()->map == "fila");
  CHECK(loaded->field().savedPlace()->spawn.position.z == doctest::Approx(3.0F));
  CHECK(loaded->field().savedPlace()->spawn.yaw == doctest::Approx(0.5F));

  // A finished game saved again stays finished; once the story plays on it saves as one.
  REQUIRE(loaded->saves().loadFile(throughText(loaded->saves().saveFile().value())));
  CHECK(loaded->progress().gameCleared());
  loaded->progress().resumeStory();
  REQUIRE(loaded->saves().loadFile(throughText(loaded->saves().saveFile().value())));
  CHECK_FALSE(loaded->progress().gameCleared());
  // A new game is never finished, and a game saved off the field keeps the mark.
  session->progress().markGameCleared(std::nullopt);
  REQUIRE(session->startNewGame());
  CHECK_FALSE(session->progress().gameCleared());
  session->progress().markGameCleared(std::nullopt);
  SaveFile placeless = session->saves().saveFile().value();
  CHECK(placeless.sections.at("field").state.find("map") == nullptr);
  REQUIRE(loaded->saves().loadFile(throughText(placeless)));
  CHECK(loaded->progress().gameCleared());
  CHECK_FALSE(loaded->field().savedPlace().has_value());
}

TEST_CASE("a game saved on the field loads with the player's and the partner's places") {
  // main_menu.c: writeSavegame keeps the player's and the partner's positions; loadSavegame and
  // initializeLoadedMap put both back.
  const TestPacks packs;
  const auto session = newGame(packs, nullptr);
  SaveFile placed = session->saves().saveFile().value();
  const auto axes = [](const char* x, const char* y, const char* z) {
    dwe::core::YamlNode position = dwe::core::YamlNode::sequence();
    for (const char* axis : {x, y, z}) {
      position.append(dwe::core::YamlNode::scalar(axis));
    }
    return position;
  };
  dwe::core::YamlNode playerOnly = dwe::core::YamlNode::mapping();
  playerOnly.set("map", dwe::core::YamlNode::scalar("room08"));
  playerOnly.set("position", axes("-300", "0", "790"));
  playerOnly.set("yaw", dwe::core::YamlNode::scalar("1.5"));
  dwe::core::YamlNode field = playerOnly;
  field.set("partner_position", axes("-196", "0", "1029"));
  field.set("partner_yaw", dwe::core::YamlNode::scalar("-0.25"));
  // The map's NPCs a battle took off before the save (slots), kept off when the game loads there.
  dwe::core::YamlNode gone = dwe::core::YamlNode::sequence();
  for (const char* slot : {"2", "5"}) {
    gone.append(dwe::core::YamlNode::scalar(slot));
  }
  field.set("gone_npcs", gone);
  placed.sections.at("field").state = field;
  REQUIRE(session->saves().loadFile(throughText(placed)));

  // Saved again, both places come back as they were.
  const auto loaded = newGame(packs, nullptr, 11);
  REQUIRE(loaded->saves().loadFile(throughText(session->saves().saveFile().value())));
  const auto& place = loaded->field().savedPlace();
  REQUIRE(place.has_value());
  CHECK(place->map == "room08");
  CHECK(place->spawn.position.x == doctest::Approx(-300.0F));
  CHECK(place->spawn.position.z == doctest::Approx(790.0F));
  CHECK(place->spawn.yaw == doctest::Approx(1.5F));
  REQUIRE(place->partner.has_value());
  CHECK(place->partner->position.x == doctest::Approx(-196.0F));
  CHECK(place->partner->position.z == doctest::Approx(1029.0F));
  CHECK(place->partner->yaw == doctest::Approx(-0.25F));
  CHECK(place->goneNpcs == std::vector<std::size_t>{2, 5});

  // A save from before the partner's place was kept loads without one: the field puts the partner
  // next to the player.
  placed.sections.at("field").state = playerOnly;
  REQUIRE(loaded->saves().loadFile(throughText(placed)));
  REQUIRE(loaded->field().savedPlace().has_value());
  CHECK_FALSE(loaded->field().savedPlace()->partner.has_value());
  CHECK(loaded->field().savedPlace()->goneNpcs.empty());
  const SaveFile resaved = loaded->saves().saveFile().value();
  CHECK(resaved.sections.at("field").state.find("partner_position") == nullptr);
  CHECK(resaved.sections.at("field").state.find("gone_npcs") == nullptr);
}

TEST_CASE("a new day autosaves only when the ruleset says so") {
  const TestPacks packs;
  // The original ruleset turns it on (save.yaml: autosave.on_new_day).
  MemorySaveStorage onStorage;
  const auto on = newGame(packs, &onStorage);
  on->clock().setSpeed(SixtyGameHoursPerSecond);
  CHECK(savedFor(play(*on, SecondsPerGameDay), AutosaveReason::NewDay));

  MemorySaveStorage offStorage;
  const auto off = newGame(packs, &offStorage);
  REQUIRE(off->rules().store().setValue("save", "autosave.on_new_day", "false").has_value());
  off->clock().setSpeed(SixtyGameHoursPerSecond);
  CHECK_FALSE(savedFor(play(*off, SecondsPerGameDay), AutosaveReason::NewDay));
}

TEST_CASE("a tuned value reaches the running session") {
  const TestPacks packs;
  const auto session = newGame(packs, nullptr);
  CHECK(session->rules().sessionRules().tamer.levelMax == 10);
  REQUIRE(session->rules().store().setValue("tamer", "level_max", "5").has_value());
  session->tick(Tick);
  CHECK(session->rules().sessionRules().tamer.levelMax == 5);
  // A value the session cannot use is refused and nothing changes.
  CHECK_FALSE(session->rules().store().setValue("tamer", "level_max", "-1").has_value());
  CHECK(session->rules().sessionRules().tamer.levelMax == 5);
}

TEST_CASE("a partner that dies is reborn as a baby") {
  const TestPacks packs;
  const auto session = newGame(packs, nullptr);
  makePartnerDie(*session);
  session->clock().setSpeed(SixtyGameHoursPerSecond);
  std::vector<PartnerEvent> events;
  for (std::int32_t step = 0; step < 120 && !has(events, EventKind::Reborn); ++step) {
    session->tick(Tick);
    const std::vector<PartnerEvent> tickEvents = session->care().takePartnerEvents();
    events.insert(events.end(), tickEvents.begin(), tickEvents.end());
  }
  CHECK(has(events, EventKind::Died));
  CHECK(has(events, EventKind::Reborn));
  CHECK(session->partner().alive());
  constexpr std::array<std::string_view, 4> Babies{"bota", "puni", "poyo", "yura"};
  CHECK(std::ranges::find(Babies, session->partner().state().species) != Babies.end());
}

TEST_CASE("the partner's events wait for the game to take them, whatever the ticks between") {
  // The game takes them once a frame and runs as many ticks as the frame's time needs: an event of
  // any of them (a sickness, a death) reaches its notice or its scene.
  const TestPacks packs;
  const auto session = newGame(packs, nullptr);
  session->care().setRebirthByStory(true);
  makePartnerDie(*session);
  session->clock().setSpeed(SixtyGameHoursPerSecond);
  for (std::int32_t step = 0; step < 120 && session->partner().alive(); ++step) {
    session->tick(Tick);
  }
  REQUIRE_FALSE(session->partner().alive());
  session->tick(Tick);
  session->tick(Tick);
  const std::vector<PartnerEvent> events = session->care().takePartnerEvents();
  CHECK(has(events, EventKind::Died));
  CHECK(session->care().takePartnerEvents().empty());
}

TEST_CASE("a partner whose death the story plays waits for the story's rebirth and its egg") {
  const TestPacks packs;
  const auto session = newGame(packs, nullptr);
  session->care().setRebirthByStory(true);
  makePartnerDie(*session);
  session->clock().setSpeed(SixtyGameHoursPerSecond);
  std::vector<PartnerEvent> events;
  for (std::int32_t step = 0; step < 120 && !has(events, EventKind::Died); ++step) {
    session->tick(Tick);
    const std::vector<PartnerEvent> tickEvents = session->care().takePartnerEvents();
    events.insert(events.end(), tickEvents.begin(), tickEvents.end());
  }
  REQUIRE(has(events, EventKind::Died));
  session->tick(Tick);
  CHECK_FALSE(session->partner().alive());
  constexpr std::size_t LastEgg = 3;
  session->care().rebirthPartner(LastEgg);
  CHECK(session->partner().alive());
  CHECK(session->partner().state().species == "yura");
}

TEST_CASE("the player counts the first partner raised and one more for each partner reborn") {
  const TestPacks packs;
  const auto session = newGame(packs, nullptr);
  // main_menu.c: initializeDefaultSavegame sets raisedCount to 1.
  CHECK(session->progress().tamer().raised == 1);
  session->care().setRebirthByStory(true);
  makePartnerDie(*session);
  session->clock().setSpeed(SixtyGameHoursPerSecond);
  for (std::int32_t step = 0; step < 120 && session->partner().alive(); ++step) {
    session->tick(Tick);
    (void)session->care().takePartnerEvents();
  }
  REQUIRE_FALSE(session->partner().alive());
  session->care().rebirthPartner(0);
  REQUIRE(session->partner().alive());
  // partner_impl.c: initializeReincarnatedPartner adds one.
  CHECK(session->progress().tamer().raised == 2);

  const auto saved = session->saves().saveFile();
  REQUIRE_MESSAGE(saved.has_value(), errorOf(saved));
  const auto loaded = newGame(packs, nullptr, 99);
  const auto read = loaded->saves().loadFile(throughText(*saved));
  REQUIRE_MESSAGE(read.has_value(), errorOf(read));
  CHECK(loaded->progress().tamer().raised == 2);
}

TEST_CASE("a partner reborn after dying autosaves") {
  const TestPacks packs;
  MemorySaveStorage storage;
  const auto session = newGame(packs, &storage);
  makePartnerDie(*session);
  session->clock().setSpeed(SixtyGameHoursPerSecond);
  constexpr double DeathAndCoalesceSeconds = 30.0;
  CHECK(savedFor(play(*session, DeathAndCoalesceSeconds), AutosaveReason::PartnerReborn));
}

TEST_CASE("the partner view shows the partner's state within the care limits") {
  const TestPacks packs;
  const auto session = newGame(packs, nullptr);
  session->clock().setSpeed(SixtyGameHoursPerSecond);
  careFor(*session, SecondsPerGameDay / 2.0);
  const dwe::session::PartnerView view = session->care().partnerView();
  const PartnerState& state = session->partner().state();
  CHECK(view.species == state.species);
  CHECK(view.alive);
  CHECK(view.happiness.value == state.mood.happiness);
  CHECK(view.happiness.min == session->rules().partnerRules().care.limits.happinessMin);
  CHECK(view.happiness.fill() >= 0.0F);
  CHECK(view.happiness.fill() <= 1.0F);
  CHECK(view.energy.max > 0);
  CHECK(view.virusBar.max == session->rules().partnerRules().care.toilet.virusBarLimit);
}

TEST_CASE(
    "the partner view carries the lifetime, the counters and the sleep schedule it lives by") {
  const TestPacks packs;
  const auto session = newGame(packs, nullptr);
  session->clock().setSpeed(SixtyGameHoursPerSecond);
  careFor(*session, SecondsPerGameDay / 2.0);
  const dwe::session::PartnerView view = session->care().partnerView();
  const PartnerState& state = session->partner().state();
  // Half a day of care moves the counters, so the view cannot be passing the defaults.
  CHECK(state.evolution.hours > 0);
  CHECK(view.lifetimeHoursLeft == state.life.remainingLifetime);
  CHECK(view.evolutionHours == state.evolution.hours);
  CHECK(view.careMistakes == state.evolution.careMistakes);
  CHECK(view.battles == state.evolution.battles);
  CHECK(view.wakeHour == state.sleep.wakeHour);
  CHECK(view.wakeMinute == state.sleep.wakeMinute);
  CHECK(view.sleepyHour == state.sleep.sleepyHour);
  CHECK(view.sleepyMinute == state.sleep.sleepyMinute);
}

TEST_CASE("slot names read as slots") {
  CHECK(slotFromName("slot_01") == SlotId{.kind = SlotKind::Manual, .index = 1});
  CHECK(slotFromName("autosave_02.yaml") == SlotId{.kind = SlotKind::Autosave, .index = 2});
  CHECK(slotFromName("slot_15") == SlotId{.kind = SlotKind::Manual, .index = 15});
  CHECK_FALSE(slotFromName("slot_00").has_value());
  CHECK_FALSE(slotFromName("slot_100").has_value());
  CHECK_FALSE(slotFromName("slot_x1").has_value());
  CHECK_FALSE(slotFromName("save_01").has_value());
  CHECK_FALSE(slotFromName("").has_value());

  CHECK(slotName({.kind = SlotKind::Manual, .index = 3}) == "slot_03");
  CHECK(slotName({.kind = SlotKind::Autosave, .index = 12}) == "autosave_12");
  CHECK(manualSlotFromName("slot_03") == SlotId{.kind = SlotKind::Manual, .index = 3});
  CHECK_FALSE(manualSlotFromName("autosave_01").has_value());
  CHECK_FALSE(manualSlotFromName("").has_value());
}

TEST_CASE(
    "play time counts the ticks the game gives it, apart from the field's, and stops at 999:59") {
  // clock.c: tickPlaytime: every frame of the game loop, the menus and battles included, not the
  // field's game time; PLAYTIME_HOURS stops at 999 with the minutes held at 59.
  const TestPacks packs;
  const auto session = newGame(packs, nullptr);
  CHECK(session->progress().playSeconds() == doctest::Approx(0.0));
  session->tick(Tick);
  CHECK(session->progress().playSeconds() == doctest::Approx(0.0));
  constexpr double Minute = 60.0;
  session->progress().countPlayTime(Minute);
  CHECK(session->progress().playSeconds() == doctest::Approx(Minute));
  constexpr double Hour = 3600.0;
  constexpr double ThousandHours = 1000.0 * Hour;
  session->progress().countPlayTime(ThousandHours);
  const auto shown = static_cast<std::int64_t>(session->progress().playSeconds());
  CHECK(shown / static_cast<std::int64_t>(Hour) == 999);
  CHECK(shown % static_cast<std::int64_t>(Hour) / static_cast<std::int64_t>(Minute) == 59);
}

TEST_CASE(
    "a game saves the mode it plays; a save from before the modes or the variants plays Folder "
    "Mode") {
  const TestPacks packs;
  auto created = GameSession::create({.files = &packs.files(),
                                      .rulesetId = "original",
                                      .rules = std::nullopt,
                                      .modeId = "arena",
                                      .species = dwe::session::testing::madeUpTable(),
                                      .seed = 7,
                                      .storage = nullptr,
                                      .gameVersion = "test",
                                      .wallClock = [] { return dwe::session::testing::SaveDate; },
                                      .systems = {}});
  REQUIRE_MESSAGE(created.has_value(), errorOf(created));
  GameSession& session = **created;
  REQUIRE(session.startNewGame());
  CHECK(session.rules().mode() == "arena");
  CHECK(session.saves().saveFile().value().header.summary.mode == "arena");

  SaveFile file = throughText(session.saves().saveFile().value());
  REQUIRE(file.sections.contains("mode"));
  const auto loaded = newGame(packs, nullptr, 99);
  CHECK(loaded->rules().mode() == "folder");
  REQUIRE(loaded->saves().loadFile(file));
  CHECK(loaded->rules().mode() == "arena");

  file.sections.at("mode").state.set("id", dwe::core::YamlNode::scalar("original"));
  REQUIRE(loaded->saves().loadFile(file));
  CHECK(loaded->rules().mode() == "folder");
  CHECK(summaryFromSections(file).mode == "folder");

  file.sections.erase("mode");
  REQUIRE(loaded->saves().loadFile(file));
  CHECK(loaded->rules().mode() == "folder");
}

TEST_CASE("a game saves its battle system with the mode; a save without one plays Classic") {
  const TestPacks packs;
  auto created = GameSession::create({.files = &packs.files(),
                                      .rulesetId = "original",
                                      .rules = std::nullopt,
                                      .modeId = "folder",
                                      .battle = "folder",
                                      .species = dwe::session::testing::madeUpTable(),
                                      .seed = 7,
                                      .storage = nullptr,
                                      .gameVersion = "test",
                                      .wallClock = [] { return dwe::session::testing::SaveDate; },
                                      .systems = {}});
  REQUIRE_MESSAGE(created.has_value(), errorOf(created));
  GameSession& session = **created;
  REQUIRE(session.startNewGame());
  CHECK(session.rules().battleSystem() == "folder");

  SaveFile file = throughText(session.saves().saveFile().value());
  const auto loaded = newGame(packs, nullptr, 99);
  CHECK(loaded->rules().battleSystem() == "classic");
  REQUIRE(loaded->saves().loadFile(file));
  CHECK(loaded->rules().battleSystem() == "folder");
  REQUIRE(loaded->rules().setBattleSystem("classic"));
  CHECK(loaded->rules().battleSystem() == "classic");
  CHECK_FALSE(loaded->rules().setBattleSystem("turns"));

  file.sections.at("mode").state.set("battle", dwe::core::YamlNode::scalar("turns"));
  CHECK_FALSE(loaded->saves().loadFile(file));
  file.sections.at("mode").state = dwe::core::YamlNode::mapping();
  file.sections.at("mode").state.set("id", dwe::core::YamlNode::scalar("folder"));
  REQUIRE(loaded->saves().loadFile(file));
  CHECK(loaded->rules().battleSystem() == "classic");
}
