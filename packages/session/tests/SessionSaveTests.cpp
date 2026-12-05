#include <GameSession.hpp>
#include <SaveFile.hpp>
#include <SaveSlots.hpp>
#include <SaveStorage.hpp>
#include <SessionSlotNames.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <ostream>
#include <string>

#include "SessionRig.hpp"
#include "session_fixture.hpp"

using dwe::game::save::MemorySaveStorage;
using dwe::game::save::SaveFile;
using dwe::game::save::SlotId;
using dwe::game::save::SlotKind;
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
using dwe::session::testing::session_rig::SecondsPerGameDay;
using dwe::session::testing::session_rig::throughText;

namespace {

constexpr std::int32_t RaisedDays = 2;
constexpr std::int32_t ContinuedDays = 1;

// The text of a session's save sections, with the header of `header`, to compare two playthroughs.
std::string sectionsText(const GameSession& session, const SaveFile& header) {
  auto file = session.saves().saveFile();
  REQUIRE_MESSAGE(file.has_value(), errorOf(file));
  file->header = header.header;
  const auto text = dwe::game::save::writeSaveFile(*file);
  REQUIRE_MESSAGE(text.has_value(), errorOf(text));
  return *text;
}

} // namespace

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
  CHECK(loaded->partner().random().state() == raised->partner().random().state());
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
