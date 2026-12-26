#include <SaveRecovery.hpp>
#include <SaveSettings.hpp>
#include <SaveSlots.hpp>
#include <SaveStorage.hpp>

#include <doctest/doctest.h>

#include <chrono>
#include <cstdint>
#include <ostream>
#include <string>
#include <utility>

#include "SaveTestErrors.hpp"

namespace {

using namespace dwe::game::save;

constexpr std::chrono::sys_seconds Started{std::chrono::seconds{1'790'000'000}};
constexpr std::chrono::sys_seconds OtherStarted = Started + std::chrono::hours{1};
constexpr SlotId Manual1{.kind = SlotKind::Manual, .index = 1};
constexpr SlotId Autosave1{.kind = SlotKind::Autosave, .index = 1};
constexpr SlotId Autosave2{.kind = SlotKind::Autosave, .index = 2};

SaveFile played(std::int64_t seconds, std::string label, std::chrono::sys_seconds created) {
  SaveFile file;
  file.header.gameVersion = "0.1.0";
  file.header.rulesetId = "original";
  file.header.created = created;
  file.header.updated = created + std::chrono::seconds{seconds};
  file.header.playSeconds = seconds;
  file.header.label = std::move(label);
  file.header.summary.slot = "slot_01";
  return file;
}

SaveSlots slotsOn(SaveStorage& storage) {
  return SaveSlots{storage, parseSaveSettings("manual_slots: 3\n").value()};
}

} // namespace

TEST_CASE("a recovery point has its own file and says what it is") {
  MemorySaveStorage storage;
  SaveSlots slots = slotsOn(storage);
  REQUIRE(slots.save(Manual1, played(60, "saved", Started)));
  const std::string saved = storage.read("slot_01.yaml").value().value();

  RecoveryPoints points;
  points.find(slots, Started);
  CHECK(points.write(slots, played(90, "point", Started)).value() == Autosave1);
  CHECK(storage.read("slot_01.yaml").value() == saved);
  const SaveFile point = slots.load(Autosave1).value();
  CHECK(point.header.label == "point");
  CHECK(isRecoveryPoint(point.header));
  CHECK_FALSE(isRecoveryPoint(slots.load(Manual1).value().header));

  CHECK(points.write(slots, played(95, "later", Started)).value() == Autosave1);
  CHECK(slots.load(Autosave1).value().header.label == "later");
  CHECK_FALSE(slots.load(Autosave2));
}

TEST_CASE("a recovery point never takes the place of an old autosave or of another adventure's") {
  MemorySaveStorage storage;
  SaveSlots slots = slotsOn(storage);
  storage.put("autosave_01.yaml", writeSaveFile(played(10, "old", Started)).value());
  RecoveryPoints other;
  CHECK(other.write(slots, played(20, "other", OtherStarted)).value() == Autosave2);

  RecoveryPoints points;
  points.find(slots, Started);
  CHECK(points.write(slots, played(90, "point", Started)).value().index == 3);
  CHECK(slots.load(Autosave1).value().header.label == "old");
  CHECK(slots.load(Autosave2).value().header.label == "other");
  CHECK_FALSE(slots.saveRecovery(Autosave1, played(90, "point", Started)));
  CHECK_FALSE(slots.saveRecovery(Manual1, played(90, "point", Started)));
}

TEST_CASE("a save takes away the recovery points it covers, and only those") {
  MemorySaveStorage storage;
  SaveSlots slots = slotsOn(storage);
  RecoveryPoints before;
  REQUIRE(before.write(slots, played(90, "point", Started)));

  // The game was closed and started again from an older save of the same adventure.
  RecoveryPoints points;
  points.find(slots, Started);
  REQUIRE(points.dropCovered(slots, 70));
  CHECK(slots.load(Autosave1));
  SaveFile second = played(80, "second", Started);
  second.header.updated = Started + std::chrono::hours{1};
  CHECK(points.write(slots, std::move(second)).value() == Autosave2);
  REQUIRE(points.dropCovered(slots, 90));
  CHECK_FALSE(slots.load(Autosave1));
  CHECK_FALSE(slots.load(Autosave2));
}

TEST_CASE("going back to older saves again and again does not pile up recovery points") {
  MemorySaveStorage storage;
  SaveSlots slots = slotsOn(storage);
  storage.put("autosave_01.yaml", writeSaveFile(played(10, "old", Started)).value());
  const auto leaveAt = [&](std::int64_t seconds, std::string label, std::chrono::hours when) {
    RecoveryPoints points;
    points.find(slots, Started);
    SaveFile file = played(seconds, std::move(label), Started);
    file.header.updated = Started + when;
    return points.write(slots, std::move(file)).value().index;
  };
  CHECK(leaveAt(400, "first", std::chrono::hours{1}) == 2);
  CHECK(leaveAt(300, "second", std::chrono::hours{2}) == 3);
  CHECK(leaveAt(200, "third", std::chrono::hours{3}) == 4);
  CHECK(leaveAt(100, "fourth", std::chrono::hours{4}) == 2);
  CHECK(leaveAt(50, "fifth", std::chrono::hours{5}) == 3);

  CHECK(slots.load(Autosave1).value().header.label == "old");
  CHECK(slots.load(Autosave2).value().header.label == "fourth");
  CHECK_FALSE(slots.load({.kind = SlotKind::Autosave, .index = 5}));
}

TEST_CASE("leaving in a battle does not write a point older than the one on disk") {
  MemorySaveStorage storage;
  SaveSlots slots = slotsOn(storage);
  RecoveryPoints points;
  REQUIRE(points.write(slots, played(90, "left the field", Started)));
  CHECK(points.write(slots, played(87, "before the battle", Started)).value() == Autosave1);
  CHECK(slots.load(Autosave1).value().header.label == "left the field");
  CHECK_FALSE(slots.load(Autosave2));
}

TEST_CASE("a recovery point that cannot be written leaves the last one") {
  MemorySaveStorage storage;
  SaveSlots slots = slotsOn(storage);
  RecoveryPoints points;
  REQUIRE(points.write(slots, played(90, "kept", Started)));
  storage.failNextWrite();
  CHECK_FALSE(points.write(slots, played(95, "lost", Started)));
  CHECK(slots.load(Autosave1).value().header.label == "kept");
}
