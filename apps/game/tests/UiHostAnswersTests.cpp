#include <DweUiBackend.hpp>
#include <RunningRecording.hpp>
#include <ScriptAnswers.hpp>
#include <UiContract.hpp>
#include <UiContractEntry.hpp>
#include <UiContractKeys.hpp>
#include <UiContractLookup.hpp>
#include <UiContractValue.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <ranges>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "ContractValues.hpp"
#include "GamePackUi.hpp"

namespace dwe::app {
namespace {

using ui::UiContractEntry;
using ui::UiContractKind;
using ui_backend::RunningRecording;

// What a query or an action gave, one line per value: its path in the script's table, then the
// value, a text as the hex of its bytes (`.1.name=s4b697769`), a table as `.1=table`.
using Rows = std::set<std::string, std::less<>>;

constexpr std::string_view AskScript = R"(
local function written(value)
  local kind = type(value)
  if kind == "number" then
    return string.format("%.17g", value)
  elseif kind == "string" then
    return "s" .. value:gsub(".", function(byte)
      return string.format("%02x", byte:byte())
    end)
  end
  return kind == "table" and kind or tostring(value)
end
local function walk(path, value, rows)
  if value ~= nil then
    rows[#rows + 1] = path .. "=" .. written(value)
  end
  if type(value) == "table" then
    for key, inner in pairs(value) do
      walk(path .. "." .. tostring(key), inner, rows)
    end
  end
end
local shown
function on_show(document)
  shown = document
end
function ask(name)
  local rows = {}
  local ok, first, second = pcall(calls[name])
  walk(ok and "" or "failed", first, rows)
  walk("reason", second, rows)
  shown:get("rows"):set_text(table.concat(rows, "|"))
end
)";

std::vector<const UiContractEntry*> entriesOf(UiContractKind kind) {
  std::vector<const UiContractEntry*> found;
  for (const UiContractEntry& entry : contract::gameUiContract()) {
    if (entry.kind == kind) {
      found.push_back(&entry);
    }
  }
  return found;
}

std::string askingDocument() {
  std::string calls = "calls = {\n";
  for (const UiContractEntry& entry : contract::gameUiContract()) {
    if (entry.kind == UiContractKind::Query || entry.kind == UiContractKind::Action) {
      calls += std::format("  [\"{0}\"] = function() return {0}({1}) end,\n", entry.name,
                           test::writtenArguments(entry.signature));
    }
  }
  return std::format("<rml><head><script>\n{}}}\n{}</script></head><body><p id=\"rows\"/></body>"
                     "</rml>",
                     calls, AskScript);
}

Rows rowsIn(std::string_view text) {
  Rows rows;
  for (const auto row : std::views::split(text, '|')) {
    if (!row.empty()) {
      rows.emplace(row.begin(), row.end());
    }
  }
  return rows;
}

// The documents' own Lua, asked by a document over the game's pack.
struct ClassicSide {
  test::GamePackUi game{"en",
                        [](assets::MemoryFileSystem& memory) {
                          memory.addFile("packs/tests/pack.yaml",
                                         "id: tests\nversion: 0.1.0\nlayer: base\npriority: 2\n");
                          memory.addFile("packs/tests/ui/asking/document.rml", askingDocument());
                        },
                        "packs/tests"};

  ClassicSide() {
    game.load("asking", "ui/asking/document");
    game.ui->show("asking");
    game.ui->update();
  }

  [[nodiscard]] Rows ask(std::string_view name) const {
    const auto asked =
        game.ui->callScript("asking", "ask", std::vector<std::string>{std::string{name}});
    REQUIRE_MESSAGE(asked.has_value(), asked.error().message);
    return rowsIn(game.ui->elementText("asking", "rows"));
  }
};

std::string writtenText(std::string_view text) {
  std::string written = "s";
  for (const char byte : text) {
    written += std::format("{:02x}", static_cast<unsigned char>(byte));
  }
  return written;
}

std::string writtenValue(const dwe_ui_value& value) {
  switch (value.kind) {
  case DWE_UI_V_BOOL:
    return value.v.u != 0 ? "true" : "false";
  case DWE_UI_V_F64:
    return std::format("{:.17g}", value.v.d);
  case DWE_UI_V_STR:
    return writtenText(ui_backend::textOf(value));
  case DWE_UI_V_TABLE:
    return "table";
  default:
    return std::format("kind {}", value.kind);
  }
}

// Where each field of an answer goes in the script's table: `.members.<at>.name`, by its place in
// the contract's result_fields. A list's own index is written from its first position.
struct FieldPath {
  std::string text{};
  std::vector<std::uint32_t> firsts{};
  std::uint32_t listFirst = 1;
  bool list = false;
  bool records = false;
};

class AnswerPaths {
public:
  explicit AnswerPaths(const dwe_ui_result& result) {
    paths_.emplace(0, FieldPath{.list = (result.flags & DWE_UI_RESULT_LIST) != 0,
                                .records = result.field_count > 0});
    const FieldPath& whole = paths_.at(0);
    add(whole.list ? item(whole) : whole, result.first_field, result.field_count);
  }

  [[nodiscard]] const FieldPath& of(std::uint16_t field) const { return paths_.at(field); }

  [[nodiscard]] static std::string filled(const FieldPath& path,
                                          std::span<const std::uint16_t> places) {
    std::string made;
    std::size_t depth = 0;
    for (const char letter : path.text) {
      if (letter == '#') {
        made += std::to_string(places[depth] + path.firsts[depth]);
        ++depth;
      } else {
        made += letter;
      }
    }
    return made;
  }

  [[nodiscard]] static FieldPath item(const FieldPath& list) {
    FieldPath inner{.text = list.text + ".#", .firsts = list.firsts};
    inner.firsts.push_back(list.listFirst);
    return inner;
  }

private:
  void add(const FieldPath& around, std::uint16_t first, std::uint16_t count) {
    for (std::uint16_t at = first; at < first + count; ++at) {
      const dwe_ui_result_field& field = dwe_ui_contract_table.result_fields[at];
      FieldPath path{.text = std::format("{}.{}", around.text, field.name),
                     .firsts = around.firsts,
                     .listFirst = (field.flags & DWE_UI_RESULT_FROM_ZERO) != 0 ? 0U : 1U,
                     .list = (field.flags & DWE_UI_RESULT_LIST) != 0,
                     .records = field.field_count > 0};
      add(path.list ? item(path) : path, field.first_field, field.field_count);
      paths_.emplace(static_cast<std::uint16_t>(at + 1), std::move(path));
    }
  }

  std::map<std::uint16_t, FieldPath> paths_;
};

const dwe_ui_id_set* setOf(const dwe_ui_key& query, std::uint16_t field) {
  if (field == 0) {
    return ui_backend::valueSetOf(dwe_ui_contract_table, query.entry);
  }
  const std::uint8_t set = dwe_ui_contract_table.result_fields[field - 1].id_set;
  return set != 0 ? &dwe_ui_contract_table.id_sets[set - 1] : nullptr;
}

// A backend with no documents over the same files, asked through the host's C table.
struct HostSide {
  std::unique_ptr<ui::Ui> ui;
  ui::ContractKeys keys{&dwe_ui_contract_table};

  HostSide(const ClassicSide& classic, dwe_ui_backend_entry_fn entry) {
    auto made = ui::createUi({.files = classic.game.files.get(),
                              .texts = classic.game.texts.get(),
                              .width = 1280,
                              .height = 720,
                              .clock = {},
                              .cursor = {},
                              .engineCode = {.scripts = &script::checkEngineScript,
                                             .documents = &script::checkEngineDocument},
                              .contract = &dwe_ui_contract_table,
                              .answers = &ui_answers::scriptAnswers},
                             ui::tableBackend(entry));
    REQUIRE_MESSAGE(made.has_value(), made.error().message);
    ui = std::move(*made);
  }

  [[nodiscard]] static const dwe_ui_host& host() { return *RunningRecording::host(); }
  [[nodiscard]] static const dwe_ui_host_contract& game() { return *host().game; }
  [[nodiscard]] static std::string lastError() {
    std::uint32_t length = 0;
    const char* text = host().last_error(host().user, &length);
    return {text, length};
  }

  [[nodiscard]] dwe_ui_key key(std::uint8_t kind, std::string_view name) const {
    const std::optional<dwe_ui_key> found = keys.key(kind, name);
    REQUIRE(found.has_value());
    return *found;
  }

  [[nodiscard]] static std::vector<dwe_ui_value>
  argumentsOf(const std::vector<ui::UiValue>& values) {
    std::vector<dwe_ui_value> made;
    std::ranges::transform(values, std::back_inserter(made), ui::cValueOf);
    return made;
  }

  [[nodiscard]] std::vector<dwe_ui_field> ask(const UiContractEntry& query) const {
    const std::vector<ui::UiValue> values = test::argumentsFor(query.signature);
    const std::vector<dwe_ui_value> arguments = argumentsOf(values);
    std::vector<dwe_ui_field> rows;
    std::uint32_t needed = 0;
    const auto call = [&] {
      return game().query(host().user, key(DWE_UI_K_QUERY, query.name), arguments.data(),
                          static_cast<std::uint32_t>(arguments.size()), rows.data(),
                          static_cast<std::uint32_t>(rows.size()), &needed);
    };
    REQUIRE_MESSAGE(call() == 1, lastError());
    rows.resize(needed);
    REQUIRE(call() == 1);
    return rows;
  }

  // The answer as the script's rows: every typed value as the text or the number it stands for.
  [[nodiscard]] Rows rows(const UiContractEntry& query) const {
    const dwe_ui_key asked = key(DWE_UI_K_QUERY, query.name);
    const dwe_ui_result* result = ui::resultOf(&dwe_ui_contract_table, asked.entry);
    const AnswerPaths paths{result != nullptr ? *result : dwe_ui_result{}};
    Rows rows;
    for (const dwe_ui_field& row : ask(query)) {
      const FieldPath& path = paths.of(row.key.entry);
      const bool inList = path.list && row.value.kind != DWE_UI_V_TABLE;
      const std::string at =
          AnswerPaths::filled(inList ? AnswerPaths::item(path) : path, row.key.index);
      rows.insert(std::format(
          "{}={}", at,
          writtenValue(ui_backend::plainValue(host(), setOf(asked, row.key.entry), row.value))));
      if (row.value.kind == DWE_UI_V_TABLE && path.list && path.records) {
        for (std::uint32_t item = 0; item < row.value.v.u; ++item) {
          rows.insert(std::format("{}.{}=table", at, item + path.listFirst));
        }
      }
    }
    return rows;
  }
};

std::string differences(const Rows& classic, const Rows& host) {
  std::string text;
  for (const std::string& row : classic) {
    text += host.contains(row) ? "" : std::format("\n  only the documents: {}", row);
  }
  for (const std::string& row : host) {
    text += classic.contains(row) ? "" : std::format("\n  only the host: {}", row);
  }
  return text;
}

void checkSameAnswers(const ClassicSide& classic, const HostSide& host) {
  for (const UiContractEntry* query : entriesOf(UiContractKind::Query)) {
    const Rows expected = classic.ask(query->name);
    const Rows given = host.rows(*query);
    CHECK_MESSAGE(expected == given, query->name, differences(expected, given));
  }
}

void fillBoth(const ClassicSide& classic, const HostSide& host, std::string_view text) {
  test::fillSettings(*classic.game.ui, text);
  test::fillSettings(*host.ui, text);
}

void checkRoundTrips(dwe_ui_backend_entry_fn entry) {
  const ClassicSide classic;
  const HostSide host{classic, entry};
  checkSameAnswers(classic, host);
  fillBoth(classic, host, "x");
  checkSameAnswers(classic, host);
  fillBoth(classic, host, "1");
  checkSameAnswers(classic, host);
}

std::string commandsText(const std::vector<ui::UiCommand>& commands) {
  std::string text;
  for (const ui::UiCommand& command : commands) {
    text += std::format("{}={};", command.name, writtenValue(ui::cValueOf(command.value)));
  }
  return text;
}

} // namespace

TEST_CASE("the host answers every query with what the documents' scripts get") {
  checkRoundTrips(&RunningRecording::entry<>);
}

TEST_CASE("a backend that takes typed values gets the same answers as their kinds") {
  checkRoundTrips(&RunningRecording::entry<DWE_UI_CAP_TYPED_VALUES>);
}

TEST_CASE("an action a backend asks sends what the documents' scripts send, or says why not") {
  const ClassicSide classic;
  const HostSide host{classic, &RunningRecording::entry<>};
  const auto checkActions = [&] {
    std::ignore = classic.game.ui->takeCommands();
    std::ignore = host.ui->takeCommands();
    for (const UiContractEntry* action : entriesOf(UiContractKind::Action)) {
      CAPTURE(action->name);
      const Rows expected = classic.ask(action->name);
      const std::vector<ui::UiValue> values = test::argumentsFor(action->signature);
      const std::vector<dwe_ui_value> arguments = HostSide::argumentsOf(values);
      dwe_ui_value reason{};
      const int asked = HostSide::game().action(
          HostSide::host().user, host.key(DWE_UI_K_ACTION, action->name), arguments.data(),
          static_cast<std::uint32_t>(arguments.size()), &reason);
      CHECK((asked != 0) == expected.contains("=true"));
      if (asked == 0) {
        REQUIRE_MESSAGE(reason.kind == DWE_UI_V_STR, HostSide::lastError());
        const std::string why = ui_backend::textOf(reason).empty()
                                    ? std::string{}
                                    : std::format("reason={}", writtenValue(reason));
        CHECK((why.empty() || expected.contains(why)));
      }
      CHECK(commandsText(host.ui->takeCommands()) == commandsText(classic.game.ui->takeCommands()));
    }
  };
  checkActions();
  fillBoth(classic, host, "1");
  checkActions();
}

TEST_CASE("a query with too little room says how many rows it has, and a wrong call says why") {
  const ClassicSide classic;
  const HostSide host{classic, &RunningRecording::entry<>};
  const dwe_ui_key list = host.key(DWE_UI_K_QUERY, "options.list");
  std::array<dwe_ui_field, 2> rows{};
  std::uint32_t needed = 0;
  CHECK(HostSide::game().query(HostSide::host().user, list, nullptr, 0, rows.data(), 2, &needed) ==
        1);
  CHECK(needed > 100);
  CHECK(rows[0].key.entry == 0);
  CHECK(rows[0].value.kind == DWE_UI_V_TABLE);
  CHECK(rows[1].key.entry != 0);

  const dwe_ui_key setting = host.key(DWE_UI_K_SETTING, "save.slots");
  CHECK(HostSide::game().query(HostSide::host().user, setting, nullptr, 0, nullptr, 0, &needed) ==
        0);
  CHECK(HostSide::lastError().contains("no query"));
}

TEST_CASE("a setting's event reaches a backend with no documents, with the setting and its value") {
  const ClassicSide classic;
  const HostSide host{classic, &RunningRecording::entry<>};
  host.ui->setSetting("versus.revision", 4.0);
  host.ui->update();
  auto fired =
      RunningRecording::get()->log() | std::views::filter([](const ui_backend::Step& step) {
        return step.kind == ui_backend::StepKind::Event;
      });
  std::vector<std::string> names;
  for (const ui_backend::Step& step : fired) {
    names.push_back(host.keys.name(step.key));
    CHECK(std::ranges::contains(
        step.fields, writtenText("versus.revision"),
        [](const ui_backend::StepField& field) { return writtenValue(field.value.get()); }));
    CHECK(std::ranges::contains(step.fields, "4", [](const ui_backend::StepField& field) {
      return writtenValue(field.value.get());
    }));
  }
  CHECK(names == std::vector<std::string>{"versus.changed"});
}

TEST_CASE("the game's scripts end before the backend that asked them") {
  const ClassicSide classic;
  HostSide host{classic, &RunningRecording::entry<>};
  const dwe_ui_key query = host.key(DWE_UI_K_QUERY, "dialog.is_open");
  const dwe_ui_key action = host.key(DWE_UI_K_ACTION, "story.advance");
  const auto ask = [query] {
    std::uint32_t rows = 0;
    return HostSide::game().query(HostSide::host().user, query, nullptr, 0, nullptr, 0, &rows);
  };
  CHECK(ask() == 1);
  std::pair<int, int> last{-1, -1};
  RunningRecording::atDestroy([&](const dwe_ui_host& at) {
    last = {ask(), at.game->action(at.user, action, nullptr, 0, nullptr)};
    CHECK(HostSide::lastError().contains("closing"));
  });
  host.ui.reset();
  CHECK(last == std::pair{0, 0});
}

} // namespace dwe::app
