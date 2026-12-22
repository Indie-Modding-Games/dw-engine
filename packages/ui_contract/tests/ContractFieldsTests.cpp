#include <RunningRecording.hpp>
#include <StandInBasePacks.hpp>
#include <Ui.hpp>
#include <UiContractLookup.hpp>
#include <UiTableBackend.hpp>

#include <doctest/doctest.h>
#include <dwe_ui_contract.h>

#include <algorithm>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "ContractDesc.hpp"
#include "ContractEntry.hpp"

namespace dwe::contract {
namespace {

using ui_backend::OwnedValue;
using ui_backend::RunningRecording;
using ui_backend::Step;
using ui_backend::StepField;
using ui_backend::StepKind;

// The last step of a kind the running backend recorded.
Step lastStep(StepKind kind) {
  REQUIRE(RunningRecording::get() != nullptr);
  const std::vector<Step>& log = RunningRecording::get()->log();
  const auto found = std::ranges::find(log.rbegin(), log.rend(), kind, &Step::kind);
  REQUIRE(found != log.rend());
  return *found;
}

// A field of a recorded event by its name in the contract.
OwnedValue valueNamed(const std::vector<StepField>& fields, std::string_view name) {
  const std::span declared{dwe_ui_contract_table.result_fields,
                           dwe_ui_contract_table.result_field_count};
  for (const StepField& field : fields) {
    REQUIRE(field.key.entry > 0);
    if (declared[field.key.entry - 1U].name == name) {
      return field.value;
    }
  }
  return {};
}

std::unique_ptr<ui::Ui> recordingUi(const test_support::StandInBasePacks& packs) {
  auto made = ui::createUi(descOver(packs.files()), ui::tableBackend(&RunningRecording::entry<>));
  REQUIRE_MESSAGE(made.has_value(), made.error().message);
  return std::move(*made);
}

} // namespace

TEST_CASE("a screen's arguments reach the backend by that screen's own keys") {
  const test_support::StandInBasePacks packs{DWE_GAME_PACK};
  const std::unique_ptr<ui::Ui> made = recordingUi(packs);

  made->show("collections", true,
             {{"page", std::string{"cups"}}, {"counter", true}, {"unheard_of", 1.0}});
  const Step opened = lastStep(StepKind::ScreenOpen);
  REQUIRE(opened.fields.size() == 2);
  CHECK(opened.fields[0].key.entry == entryOf(EntryId::ArgumentCounter));
  CHECK(opened.fields[0].value == OwnedValue{ui_backend::boolValue(true)});
  CHECK(opened.fields[1].key.entry == entryOf(EntryId::ArgumentPage));
  CHECK(opened.fields[1].value == OwnedValue{ui_backend::textValue("cups")});

  made->show("save_slots", true, {{"fresh", true}});
  CHECK(lastStep(StepKind::ScreenOpen).fields.at(0).key.entry == entryOf(EntryId::ArgumentFresh));
  made->show("save_slots", true, {{"page", std::string{"cups"}}});
  CHECK(lastStep(StepKind::ScreenOpen).fields.empty());
}

TEST_CASE("an event's table reaches the backend by the contract's fields, with its version") {
  const test_support::StandInBasePacks packs{DWE_GAME_PACK};
  const std::unique_ptr<ui::Ui> made = recordingUi(packs);

  made->fireEvent("options.changed",
                  {{"name", std::string{"digital_time"}}, {"value", true}, {"unheard_of", 1.0}});
  const Step fired = lastStep(StepKind::Event);
  CHECK(fired.key.entry == entryOf(EntryId::EventOptionsChanged));
  REQUIRE(fired.fields.size() == 3);
  CHECK(valueNamed(fired.fields, "version") == OwnedValue{ui_backend::numberValue(1.0)});
  CHECK(valueNamed(fired.fields, "name") == OwnedValue{ui_backend::textValue("digital_time")});
  CHECK(valueNamed(fired.fields, "value") == OwnedValue{ui_backend::boolValue(true)});
}

TEST_CASE("every event gives the same fields") {
  for (const dwe_ui_entry_desc& entry :
       std::span{dwe_ui_contract_table.entries, dwe_ui_contract_table.entry_count}) {
    if (entry.kind != DWE_UI_K_EVENT) {
      continue;
    }
    CAPTURE(entry.name);
    const dwe_ui_result* table = ui::resultOf(&dwe_ui_contract_table, entry.entry);
    REQUIRE(table != nullptr);
    CHECK(ui::resultFieldOf(dwe_ui_contract_table, *table, "version").has_value());
    CHECK(ui::resultFieldOf(dwe_ui_contract_table, *table, "name").has_value());
    CHECK(ui::resultFieldOf(dwe_ui_contract_table, *table, "value").has_value());
    CHECK_FALSE(ui::resultFieldOf(dwe_ui_contract_table, *table, "screen").has_value());
  }
}

} // namespace dwe::contract
