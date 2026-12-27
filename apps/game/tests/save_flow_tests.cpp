#include <SaveFile.hpp>
#include <SaveSettings.hpp>
#include <SaveSlots.hpp>
#include <SaveStorage.hpp>
#include <ScreenSettings.hpp>
#include <Ui.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <optional>
#include <string>
#include <string_view>

#include "save_flow.hpp"

namespace {

using dwe::app::dialogSettings;
using dwe::app::PlayStart;
using dwe::app::SaveDialog;
using dwe::app::SaveFlow;
using dwe::app::SaveNames;
using dwe::app::SlotListMode;
using dwe::game::save::MemorySaveStorage;
using dwe::game::save::SaveFile;
using dwe::game::save::SaveSlots;
using dwe::game::save::SlotId;
using dwe::game::save::SlotKind;
using dwe::screens::ScreenSettings;
using dwe::ui::UiValue;

constexpr SlotId FlowSlot1{.kind = SlotKind::Manual, .index = 1};
constexpr SlotId Slot2{.kind = SlotKind::Manual, .index = 2};
constexpr SlotId Slot3{.kind = SlotKind::Manual, .index = 3};
constexpr SlotId Autosave1{.kind = SlotKind::Autosave, .index = 1};

SaveFile saveOf(std::string species) {
  using namespace std::chrono;
  SaveFile file;
  file.header.gameVersion = "0.1.0";
  file.header.rulesetId = "original";
  file.header.created = sys_days{2026y / October / 22};
  file.header.updated = file.header.created;
  file.header.playSeconds = 90;
  file.header.summary.species = std::move(species);
  file.header.summary.map = "twna01";
  return file;
}

UiValue flowValueOf(const ScreenSettings& settings, std::string_view name) {
  const auto found = std::ranges::find(settings, name, &dwe::screens::ScreenSetting::name);
  return found == settings.end() ? UiValue{} : found->value;
}

SaveNames names() {
  return {.species = [](std::string_view id) { return "names." + std::string{id}; },
          .map = [](std::string_view) { return std::string{}; },
          .mode = [](std::string_view id) { return "modes." + std::string{id} + "_name"; },
          .rulesetInstalled = {}};
}

// Three manual slots: an empty slot 1, a save in slot 2, a damaged slot 3 with its backup; and an
// old autosave from a newer game.
struct Slots {
  MemorySaveStorage storage;
  SaveSlots slots{storage, {.manualSlots = 3}};

  Slots() {
    REQUIRE(slots.save(Slot2, saveOf("agumon")).has_value());
    REQUIRE(slots.save(Slot3, saveOf("gabumon")).has_value());
    REQUIRE(slots.save(Slot3, saveOf("gabumon")).has_value());
    storage.put("slot_03.yaml", "format: dwe-save\n");
    storage.put("autosave_01.yaml", "format: dwe-save\nformat_version: 99\n");
  }
};

} // namespace

TEST_CASE("without slots a new game is all the title screen offers") {
  SaveFlow flow{nullptr, {}};
  CHECK_FALSE(flow.keepsSaves());
  CHECK(flowValueOf(flow.titleSettings(), "save.can_continue") == UiValue{false});
}

TEST_CASE("a new game lists the empty slots and is saved to the one chosen") {
  Slots slots;
  SaveFlow flow{&slots.slots, names()};
  CHECK(flowValueOf(flow.titleSettings(), "save.can_continue") == UiValue{true});
  const ScreenSettings list = flow.open(SlotListMode::NewGame);
  CHECK(flowValueOf(list, "save.slots") == UiValue{1.0});
  CHECK(flowValueOf(list, "save.slots.mode") == UiValue{std::string{"new"}});
  CHECK(flowValueOf(list, "save.slot.0.number") == UiValue{1.0});
  CHECK(flowValueOf(list, "save.slot.0.state") == UiValue{std::string{"empty"}});

  CHECK_FALSE(flow.choose(1).has_value());
  CHECK(flow.choose(0) ==
        SaveDialog{.text = "save.confirm_new", .file = {}, .question = true, .startOnYes = true});
  CHECK_FALSE(flow.answer(false).has_value());
  CHECK_FALSE(flow.answer(true).has_value());
  REQUIRE(flow.choose(0).has_value());
  CHECK(flow.answer(true) ==
        PlayStart{
            .load = std::nullopt, .backup = false, .saveTo = FlowSlot1, .choice = std::nullopt});

  // Without saving, the game starts with no slot to save to and none to autosave in.
  CHECK(flow.chooseWithoutSaving().text == "save.slots.no_save_warning");
  CHECK(flow.answer(true) == PlayStart{.load = std::nullopt,
                                       .backup = false,
                                       .saveTo = std::nullopt,
                                       .choice = std::nullopt,
                                       .withoutSaving = true});
}

TEST_CASE("continue lists the saves and says why one cannot be loaded") {
  Slots slots;
  SaveFlow flow{&slots.slots, names()};
  const ScreenSettings list = flow.open(SlotListMode::Continue);
  CHECK(flowValueOf(list, "save.slots") == UiValue{3.0});
  CHECK(flowValueOf(list, "save.slots.manual") == UiValue{3.0});
  CHECK(flowValueOf(list, "save.slots.autosave") == UiValue{1.0});
  CHECK(flowValueOf(list, "save.slot.0.number") == UiValue{2.0});
  CHECK(flowValueOf(list, "save.slot.0.species_key") == UiValue{std::string{"names.agumon"}});
  CHECK(flowValueOf(list, "save.slot.0.map") == UiValue{std::string{"twna01"}});
  CHECK(flowValueOf(list, "save.slot.0.updated") == UiValue{std::string{"2026-10-22"}});
  CHECK(flowValueOf(list, "save.slot.0.mode") == UiValue{std::string{"folder"}});
  CHECK(flowValueOf(list, "save.slot.0.mode_key") == UiValue{std::string{"modes.folder_name"}});
  CHECK(flowValueOf(list, "save.slot.1.state") == UiValue{std::string{"damaged"}});
  CHECK(flowValueOf(list, "save.slot.2.kind") == UiValue{std::string{"autosave"}});
  CHECK(flowValueOf(list, "save.slot.2.state") == UiValue{std::string{"newer"}});

  CHECK(flow.choose(0) ==
        SaveDialog{
            .text = "save.confirm_continue", .file = {}, .question = true, .startOnYes = true});
  CHECK(flow.answer(true) ==
        PlayStart{.load = Slot2, .backup = false, .saveTo = std::nullopt, .choice = std::nullopt});

  CHECK(flow.choose(1) == SaveDialog{.text = "save.damaged_use_backup",
                                     .file = "slot_03.yaml",
                                     .question = true,
                                     .startOnYes = false});
  CHECK(flow.answer(true) ==
        PlayStart{.load = Slot3, .backup = true, .saveTo = std::nullopt, .choice = std::nullopt});

  CHECK(flow.choose(2) == SaveDialog{.text = "save.too_new",
                                     .file = "autosave_01.yaml",
                                     .question = false,
                                     .startOnYes = false});
  CHECK_FALSE(flow.answer(true).has_value());
}

TEST_CASE("a save of a ruleset the packs lack says which pack it needs and is not continued") {
  Slots slots;
  SaveFile expansion = saveOf("agumon");
  expansion.header.rulesetId = "expansion";
  expansion.header.updated += std::chrono::days{1};
  REQUIRE(slots.slots.save(FlowSlot1, expansion).has_value());
  SaveNames known = names();
  known.rulesetInstalled = [](std::string_view id) { return id == "original"; };
  SaveFlow flow{&slots.slots, known};

  const ScreenSettings list = flow.open(SlotListMode::Continue);
  CHECK(flowValueOf(list, "save.slot.0.number") == UiValue{1.0});
  CHECK(flowValueOf(list, "save.slot.0.state") == UiValue{std::string{"pack"}});
  CHECK(flowValueOf(list, "save.slot.0.pack") == UiValue{std::string{"expansion"}});
  CHECK(flowValueOf(list, "save.slot.1.state") == UiValue{std::string{"saved"}});
  CHECK(flowValueOf(list, "save.slot.1.pack") == UiValue{std::string{}});
  // The newest save the packs can play is the one continuing starts on, not the newer expansion
  // one.
  CHECK(flowValueOf(list, "save.slots.newest") == UiValue{1.0});

  CHECK(flow.choose(0) == SaveDialog{.text = "save.pack_missing",
                                     .file = "expansion",
                                     .question = false,
                                     .startOnYes = false});
  CHECK_FALSE(flow.answer(true).has_value());
  CHECK(flow.choose(1)->question);
}

TEST_CASE("erase lists the saves this game can write and erases the one confirmed") {
  Slots slots;
  SaveFlow flow{&slots.slots, names()};
  const ScreenSettings list = flow.open(SlotListMode::Erase);
  CHECK(flowValueOf(list, "save.slots.mode") == UiValue{std::string{"erase"}});
  CHECK(flowValueOf(list, "save.slots") == UiValue{2.0});
  CHECK(flowValueOf(list, "save.slot.0.number") == UiValue{2.0});
  CHECK(flowValueOf(list, "save.slot.1.state") == UiValue{std::string{"damaged"}});

  CHECK(flow.choose(0) == SaveDialog{.text = "save.confirm_erase",
                                     .file = "slot_02.yaml",
                                     .question = true,
                                     .startOnYes = false});
  CHECK(flow.erasing());
  CHECK_FALSE(flow.answerErase(false).has_value());
  CHECK_FALSE(flow.erasing());
  CHECK(slots.slots.list()[1].state == dwe::game::save::SlotInfo::State::Saved);

  REQUIRE(flow.choose(0).has_value());
  CHECK_FALSE(flow.answerErase(true).has_value());
  CHECK(slots.slots.list()[1].state == dwe::game::save::SlotInfo::State::Empty);
  CHECK(flowValueOf(flow.open(SlotListMode::Erase), "save.slots") == UiValue{1.0});
  // A start answer forgets an erase question left open.
  REQUIRE(flow.choose(0).has_value());
  CHECK_FALSE(flow.answer(true).has_value());
  CHECK_FALSE(flow.erasing());
}

TEST_CASE("a damaged save with no backup is only a notice") {
  MemorySaveStorage storage;
  SaveSlots slots{storage, {.manualSlots = 1}};
  storage.put("slot_01.yaml", "format: dwe-save\n");
  SaveFlow flow{&slots, {}};
  CHECK(flowValueOf(flow.open(SlotListMode::NewGame), "save.slots") == UiValue{0.0});
  static_cast<void>(flow.open(SlotListMode::Continue));
  CHECK(flow.choose(0) == SaveDialog{.text = "save.damaged_no_backup",
                                     .file = "slot_01.yaml",
                                     .question = false,
                                     .startOnYes = false});
  CHECK_FALSE(flow.answer(true).has_value());
}

TEST_CASE("a game that did not start says whether the start or the save failed, the file and why") {
  const PlayStart inFirst{
      .load = std::nullopt, .backup = false, .saveTo = FlowSlot1, .choice = std::nullopt};
  CHECK(SaveFlow::startFailed(inFirst, true, "disk full") ==
        SaveDialog{.text = "save.failed",
                   .file = "slot_01.yaml: disk full",
                   .question = false,
                   .startOnYes = false});
  CHECK(SaveFlow::startFailed(inFirst, false, "map 1: no floor") ==
        SaveDialog{.text = "save.start_failed",
                   .file = "map 1: no floor",
                   .question = false,
                   .startOnYes = false});
  CHECK(SaveFlow::startFailed(inFirst, false, {}).file.empty());
  CHECK(SaveFlow::startFailed({}, false, "map 1").text == "save.start_failed");
  CHECK(SaveFlow::startFailed(
            {.load = Slot3, .backup = true, .saveTo = std::nullopt, .choice = std::nullopt}, false,
            {})
            .file == "slot_03.yaml.bak");
  CHECK(SaveFlow::startFailed(
            {.load = Autosave1, .backup = false, .saveTo = std::nullopt, .choice = std::nullopt},
            false, "line 3") == SaveDialog{.text = "save.load_failed",
                                           .file = "autosave_01.yaml: line 3",
                                           .question = false,
                                           .startOnYes = false});
}

TEST_CASE("a long cause is cut to what the notice holds, between two characters") {
  const std::string plain(200, 'a');
  CHECK(SaveFlow::startFailed({}, false, plain).file == std::string(160, 'a') + "...");
  // The 160th byte is the second one of an accented letter.
  const std::string accented = std::string(159, 'a') + "\u00e9" + std::string(40, 'a');
  CHECK(SaveFlow::startFailed({}, false, accented).file == std::string(159, 'a') + "...");
}

TEST_CASE("continue starts on the newest save and loads a slot at once, old autosaves apart") {
  using namespace std::chrono;
  MemorySaveStorage storage;
  SaveSlots slots{storage, {.manualSlots = 2}};
  const auto savedAt = [](SaveFile file, std::string slot, sys_seconds updated) {
    file.header.summary.slot = std::move(slot);
    file.header.updated = updated;
    return file;
  };
  const sys_seconds manualTime = sys_days{2026y / November / 3} + 19h + 30min;
  REQUIRE(slots.save(FlowSlot1, savedAt(saveOf("gabumon"), "slot_01", manualTime)));
  REQUIRE(slots.save(Slot2, savedAt(saveOf("agumon"), "slot_02", manualTime + 1min)));
  // An old autosave of slot 1's playthrough, newer than both: listed apart, read-only.
  constexpr SlotId Autosave2{.kind = SlotKind::Autosave, .index = 2};
  storage.put("autosave_02.yaml", dwe::game::save::writeSaveFile(
                                      savedAt(saveOf("gabumon"), "slot_01", manualTime + 2min))
                                      .value());
  SaveFlow flow{&slots, names()};
  ScreenSettings list = flow.open(SlotListMode::Continue);
  REQUIRE(flowValueOf(list, "save.slots") == UiValue{3.0});
  CHECK(flowValueOf(list, "save.slots.autosave") == UiValue{1.0});
  CHECK(flowValueOf(list, "save.slot.2.kind") == UiValue{std::string{"autosave"}});
  CHECK(flowValueOf(list, "save.slot.2.number") == UiValue{2.0});
  CHECK(flowValueOf(list, "save.slots.newest") == UiValue{2.0});

  // A slot holds its playthrough's newest save: continuing loads it with no other question.
  CHECK(flow.choose(0)->text == "save.confirm_continue");
  CHECK(flow.answer(true) ==
        PlayStart{
            .load = FlowSlot1, .backup = false, .saveTo = std::nullopt, .choice = std::nullopt});
  CHECK(flow.choose(2)->text == "save.confirm_continue");
  CHECK(flow.answer(true) ==
        PlayStart{
            .load = Autosave2, .backup = false, .saveTo = std::nullopt, .choice = std::nullopt});

  // Once the old autosave is gone, the newest is slot 2; a new game's list marks none.
  REQUIRE(slots.erase(Autosave2));
  list = flow.open(SlotListMode::Continue);
  CHECK(flowValueOf(list, "save.slots") == UiValue{2.0});
  CHECK(flowValueOf(list, "save.slots.autosave") == UiValue{0.0});
  CHECK(flowValueOf(list, "save.slots.newest") == UiValue{1.0});
  CHECK(flowValueOf(flow.open(SlotListMode::NewGame), "save.slots.newest") == UiValue{-1.0});
}
