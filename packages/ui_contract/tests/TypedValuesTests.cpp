#include <DweUiBackend.hpp>
#include <EntryId.hpp>
#include <LocalizationCatalog.hpp>
#include <RunningRecording.hpp>
#include <StandInBasePacks.hpp>
#include <Ui.hpp>
#include <UiContractKeys.hpp>
#include <UiContractLookup.hpp>
#include <UiContractTypes.hpp>
#include <UiContractValue.hpp>

#include <doctest/doctest.h>
#include <dwe_ui_contract.h>

#include <array>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "OpenTestUi.hpp"

namespace dwe::contract {
namespace {

using ui_backend::OwnedValue;
using ui_backend::RunningRecording;

constexpr std::string_view KnownText = "common.back";
constexpr std::string_view Picture = "ui/medals/master_carer";

localization::Catalog textsOf(const test_support::StandInBasePacks& packs) {
  auto texts = localization::Catalog::load(packs.files(), localization::FallbackLanguage);
  REQUIRE(texts.has_value());
  REQUIRE(texts->find(KnownText).has_value());
  return std::move(*texts);
}

// The value the running backend last pulled for a setting, by its name.
dwe_ui_value pulled(std::string_view name) {
  const ui::ContractKeys keys{&dwe_ui_contract_table};
  const std::optional<dwe_ui_key> key = keys.key(DWE_UI_K_SETTING, name);
  REQUIRE(key.has_value());
  const OwnedValue* value = RunningRecording::get()->setting(*key);
  REQUIRE(value != nullptr);
  return value->get();
}

void publishOneOfEach(ui::Ui& ui) {
  ui.setSetting("save.slots", 3.0);
  ui.setSetting("save.slots.mode", std::string{"erase"});
  ui.setSetting("save.slot.0.map_key", std::string{KnownText});
  ui.setSetting("collections.medal.1.picture", std::string{Picture});
  ui.setSetting("save.slot.0.nickname", std::string{"Kiwi"});
  ui.update();
}

} // namespace

TEST_CASE("a backend that takes typed values gets each one as its kind in the contract") {
  const test_support::StandInBasePacks packs{DWE_GAME_PACK};
  const std::unique_ptr<ui::Ui> made =
      openUi(packs, &RunningRecording::entry<DWE_UI_CAP_TYPED_VALUES>);
  publishOneOfEach(*made);

  CHECK(pulled("save.slots").kind == DWE_UI_V_INT);
  CHECK(pulled("save.slots").v.i == 3);
  CHECK(pulled("save.slots.mode").kind == DWE_UI_V_ENUM);
  CHECK(pulled("save.slot.0.map_key").kind == DWE_UI_V_TEXTKEY);
  CHECK(pulled("collections.medal.1.picture").kind == DWE_UI_V_ASSET);
  CHECK(pulled("save.slot.0.nickname").kind == DWE_UI_V_STR);

  made->setSetting("save.slot.0.map_key", std::string{"A name of the player's"});
  made->setSetting("save.slots", 2.5);
  made->update();
  CHECK(pulled("save.slot.0.map_key").kind == DWE_UI_V_STR);
  CHECK(pulled("save.slots").kind == DWE_UI_V_F64);
}

TEST_CASE("a backend that does not say it takes typed values gets texts and doubles") {
  const test_support::StandInBasePacks packs{DWE_GAME_PACK};
  const std::unique_ptr<ui::Ui> made = openUi(packs, &RunningRecording::entry<>);
  publishOneOfEach(*made);
  CHECK(pulled("save.slots").kind == DWE_UI_V_F64);
  CHECK(ui_backend::textOf(pulled("save.slots.mode")) == "erase");
  CHECK(ui_backend::textOf(pulled("save.slot.0.map_key")) == KnownText);
  CHECK(ui_backend::textOf(pulled("collections.medal.1.picture")) == Picture);
}

TEST_CASE("every entry's typed value goes back to the number or the text it was") {
  const test_support::StandInBasePacks packs{DWE_GAME_PACK};
  const localization::Catalog texts = textsOf(packs);
  ui::ContractTypes types{&texts};
  for (const dwe_ui_entry_desc& entry :
       std::span{dwe_ui_contract_table.entries, dwe_ui_contract_table.entry_count}) {
    CAPTURE(entry.name);
    const ui::ContractKind kind = ui::kindOf(&dwe_ui_contract_table, entry.entry);
    CHECK((kind.value == DWE_UI_V_ENUM) == (kind.set != nullptr));
    ui::UiValue value;
    switch (kind.value) {
    case DWE_UI_V_INT:
    case DWE_UI_V_FIXED:
    case DWE_UI_V_F64:
      value = -7.0;
      break;
    case DWE_UI_V_ENUM:
      value = std::string{kind.set->values[kind.set->count - 1]};
      break;
    case DWE_UI_V_BOOL:
      value = true;
      break;
    default:
      value = std::string{KnownText};
      break;
    }
    const dwe_ui_value typed = types.typed(kind, ui::cValueOf(value));
    if (kind.value != DWE_UI_V_NONE && kind.value != DWE_UI_V_ANY && kind.value != DWE_UI_V_TABLE) {
      CHECK(typed.kind == kind.value);
    }
    CHECK(types.plain(kind, typed) == value);
  }
}

TEST_CASE("numbers past a kind's range cross as doubles, and an empty text key or asset is 0") {
  ui::ContractTypes types{nullptr};
  const auto number = [&types](std::uint8_t kind, double value) {
    return types.typed({.value = kind}, ui_backend::numberValue(value));
  };
  CHECK(number(DWE_UI_V_INT, 3e9).kind == DWE_UI_V_F64);
  CHECK(number(DWE_UI_V_FIXED, 1.5).v.i == 0x18000);
  CHECK(number(DWE_UI_V_FIXED, 40000.0).kind == DWE_UI_V_F64);
  const dwe_ui_value none = types.typed({.value = DWE_UI_V_TEXTKEY}, ui_backend::textValue(""));
  CHECK(none.kind == DWE_UI_V_TEXTKEY);
  CHECK(none.v.u == 0);
  CHECK(types.plain({.value = DWE_UI_V_TEXTKEY}, none) == ui::UiValue{std::string{}});
  CHECK(types.text(DWE_UI_V_ASSET, 9) == std::nullopt);
}

TEST_CASE("a command's typed value reaches the game as the number or the text it stands for") {
  const test_support::StandInBasePacks packs{DWE_GAME_PACK};
  const std::unique_ptr<ui::Ui> made =
      openUi(packs, &RunningRecording::entry<DWE_UI_CAP_TYPED_VALUES>);
  const ui::ContractKeys keys{&dwe_ui_contract_table};
  const std::optional<dwe_ui_key> slot = keys.key(DWE_UI_K_COMMAND, "choose_slot");
  REQUIRE(slot.has_value());
  const dwe_ui_host& host = *RunningRecording::host();
  const std::uint32_t id = host.game->id_of(host.user, DWE_UI_V_ASSET, Picture.data(),
                                            static_cast<std::uint32_t>(Picture.size()));
  CHECK(id != 0);
  RunningRecording::get()->queueCommand(
      *slot, OwnedValue{{.kind = DWE_UI_V_ASSET, .flags = 0, .aux = 0, .v = {.u = id}}});
  RunningRecording::get()->queueCommand(
      *slot, OwnedValue{{.kind = DWE_UI_V_INT, .flags = 0, .aux = 0, .v = {.i = -2}}});
  made->update();
  const std::vector<ui::UiCommand> sent = made->takeCommands();
  REQUIRE(sent.size() == 2);
  CHECK(sent[0].value == ui::UiValue{std::string{Picture}});
  CHECK(sent[1].value == ui::UiValue{-2.0});
}

TEST_CASE("the backend's helper turns a typed value into the text or the number it stands for") {
  constexpr std::array<const char*, 2> Trees{"oak", "pine"};
  const dwe_ui_id_set trees{.name = "tree", .count = 2, .max = 2, .values = Trees.data()};
  dwe_ui_host_contract game{};
  game.size = sizeof(game);
  game.id_text = [](void* /*user*/, std::uint32_t kind, std::uint32_t id, std::uint32_t* length) {
    const std::string_view text = kind == DWE_UI_V_TEXTKEY && id == 4 ? "ui.back" : "";
    *length = static_cast<std::uint32_t>(text.size());
    return text.data();
  };
  dwe_ui_host host{};
  host.game = &game;
  const auto plain = [&](std::uint8_t kind, std::uint32_t held) {
    return OwnedValue{ui_backend::plainValue(
        host, &trees, {.kind = kind, .flags = 0, .aux = 0, .v = {.u = held}})};
  };
  CHECK(plain(DWE_UI_V_ENUM, 1) == OwnedValue{ui_backend::textValue("pine")});
  CHECK(plain(DWE_UI_V_ENUM, 2) == OwnedValue{});
  CHECK(plain(DWE_UI_V_TEXTKEY, 4) == OwnedValue{ui_backend::textValue("ui.back")});
  CHECK(plain(DWE_UI_V_TEXTKEY, 0) == OwnedValue{ui_backend::textValue("")});
  CHECK(plain(DWE_UI_V_INT, 6) == OwnedValue{ui_backend::numberValue(6.0)});
  CHECK(plain(DWE_UI_V_FIXED, 0x8000) == OwnedValue{ui_backend::numberValue(0.5)});
  CHECK(plain(DWE_UI_V_BOOL, 1) == OwnedValue{ui_backend::boolValue(true)});
}

} // namespace dwe::contract
