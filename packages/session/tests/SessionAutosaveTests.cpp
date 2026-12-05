#include <GameSession.hpp>
#include <PartnerEvents.hpp>
#include <SaveFile.hpp>
#include <SaveSlots.hpp>
#include <SaveStorage.hpp>
#include <SessionActivities.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <ostream>
#include <string>
#include <vector>

#include "SessionRig.hpp"
#include "session_fixture.hpp"

using dwe::game::partner::EventKind;
using dwe::game::save::AutosaveReason;
using dwe::game::save::MemorySaveStorage;
using dwe::game::save::SaveFile;
using dwe::game::save::SlotId;
using dwe::game::save::SlotKind;
using dwe::session::Autosave;
using dwe::session::GameSession;
using dwe::session::testing::errorOf;
using dwe::session::testing::newGame;
using dwe::session::testing::SixtyGameHoursPerSecond;
using dwe::session::testing::TestPacks;
using dwe::session::testing::Tick;
using dwe::session::testing::session_rig::has;
using dwe::session::testing::session_rig::play;
using dwe::session::testing::session_rig::savedFor;
using dwe::session::testing::session_rig::SecondsPerGameDay;

namespace {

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

} // namespace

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
