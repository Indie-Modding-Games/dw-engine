#include <AssetId.hpp>
#include <FileSystem.hpp>
#include <ScriptAnswers.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::ui_answers {
namespace {

using ui::AnswerCall;
using ui::AnswerRow;
using ui::UiValue;

// The fields of a pet: its name, its marks and its home, with a name of its own.
constexpr dwe_ui_result_field fieldOf(const char* name, std::uint8_t kind, std::uint8_t flags = 0,
                                      std::uint16_t first = 0, std::uint16_t count = 0) {
  dwe_ui_result_field field{};
  field.name = name;
  field.value_kind = kind;
  field.flags = flags;
  field.first_field = first;
  field.field_count = count;
  return field;
}
constexpr std::array PetFields{
    fieldOf("name", DWE_UI_V_STR), fieldOf("marks", DWE_UI_V_INT, DWE_UI_RESULT_LIST),
    fieldOf("home", DWE_UI_V_TABLE, 0, 3, 1), fieldOf("name", DWE_UI_V_STR)};
constexpr dwe_ui_result Pet = [] {
  dwe_ui_result pet{};
  pet.entry = 1;
  pet.field_count = 3;
  return pet;
}();
constexpr dwe_ui_contract Contract = [] {
  dwe_ui_contract contract{};
  contract.size = sizeof(contract);
  contract.result_field_count = PetFields.size();
  contract.result_fields = PetFields.data();
  return contract;
}();

struct Answers {
  assets::MemoryFileSystem memory;
  std::unique_ptr<assets::VirtualFileSystem> files;
  std::map<std::string, UiValue, std::less<>> settings;
  std::vector<std::string> sent;
  std::unique_ptr<ui::ContractAnswers> answers;

  explicit Answers(std::string_view script) {
    memory.addFile("pack/pack.yaml", std::string_view{"id: base\nversion: 0.1.0\nlayer: base\n"});
    memory.addFile("pack/ui/api/broken.lua", std::string_view{"error('broken')"});
    memory.addFile("pack/ui/api/pet.lua", script);
    const std::array packs{assets::PackLocation{.fileSystem = &memory,
                                                .root = "pack",
                                                .fillsGaps = false,
                                                .origin = assets::PackOrigin::Engine}};
    auto mounted = assets::VirtualFileSystem::mount(packs);
    REQUIRE(mounted.has_value());
    files = std::make_unique<assets::VirtualFileSystem>(std::move(*mounted));
    auto made = scriptAnswers(
        {.files = files.get(),
         .texts = nullptr,
         .setting = [this](std::string_view name) { return settings[std::string{name}]; },
         .send = [this](std::string_view command,
                        const UiValue& /*value*/) { sent.emplace_back(command); },
         .isOpen = [](std::string_view screen) { return screen == "yard"; }});
    REQUIRE(made.has_value());
    answers = std::move(*made);
  }

  [[nodiscard]] core::Result<std::vector<AnswerRow>> ask(std::string_view name,
                                                         const dwe_ui_result* result = nullptr) {
    return answers->query({.name = name, .arguments = {}, .contract = &Contract, .result = result});
  }
};

} // namespace

TEST_CASE("a query's table crosses as rows, each list and record before what it holds") {
  Answers pets{"pet = {}\n"
               "function pet.get()\n"
               "  return {name = ui.setting('pet.name'), marks = {3, 4}, home = {name = 'yard'},\n"
               "          extra = 1}\n"
               "end"};
  pets.settings["pet.name"] = std::string{"Kiwi"};
  const auto rows = pets.ask("pet.get", &Pet);
  REQUIRE_MESSAGE(rows.has_value(), rows.error().message);
  REQUIRE(rows->size() == 7);
  CHECK((*rows)[0].count == 1U);
  CHECK((*rows)[1].field == 1);
  CHECK((*rows)[1].value == UiValue{std::string{"Kiwi"}});
  CHECK((*rows)[2].count == 2U);
  CHECK((*rows)[4].at[0] == 1);
  CHECK((*rows)[4].value == UiValue{4.0});
  CHECK((*rows)[5].count == 1U);
  CHECK((*rows)[6].field == 4);
  CHECK((*rows)[6].value == UiValue{std::string{"yard"}});
}

TEST_CASE("an answer of another shape than the contract's says which field") {
  Answers pets{"pet = {}\n"
               "function pet.nested() return {name = {}} end\n"
               "function pet.flat() return {marks = 3} end\n"
               "function pet.count() return 5 end\n"
               "function pet.none() return nil end"};
  CHECK(pets.ask("pet.nested", &Pet).error().message == "pet.nested: name is a table, not a value");
  CHECK(pets.ask("pet.flat", &Pet).error().message == "pet.flat: marks is a value, not a table");
  CHECK(pets.ask("pet.count", &Pet).error().message == "pet.count gives no table");
  CHECK(pets.ask("pet.nested").error().message == "pet.nested gives a table with no fields");
  CHECK(pets.ask("pet.count")->front().value == UiValue{5.0});
  CHECK(pets.ask("pet.none", &Pet)->empty());
  CHECK(pets.ask("pet.missing").error().message == "the UI API has no pet.missing");
}

TEST_CASE("an action sends its command or says why not, and a script's event sources are kept") {
  Answers pets{"pet = {}\n"
               "event_source('pet.fed', 'pet.changed', true)\n"
               "function pet.feed()\n"
               "  if ui.is_visible('yard') then ui.send('feed', 1) return true end\n"
               "end\n"
               "function pet.sell() return false, 'not_yours' end"};
  CHECK(*pets.answers->action({.name = "pet.feed", .arguments = {}}) == std::nullopt);
  CHECK(pets.sent == std::vector<std::string>{"feed"});
  CHECK(**pets.answers->action({.name = "pet.sell", .arguments = {}}) == "not_yours");
  REQUIRE(pets.answers->eventSources().size() == 1);
  CHECK(pets.answers->eventSources().front().event == "pet.changed");
  CHECK(pets.answers->eventSources().front().when == UiValue{true});
}

} // namespace dwe::ui_answers
