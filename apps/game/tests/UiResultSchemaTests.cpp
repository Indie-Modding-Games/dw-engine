#include <UiContract.hpp>
#include <UiContractEntry.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <charconv>
#include <format>
#include <ranges>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "GamePackUi.hpp"

namespace dwe::app {
namespace {

using ui::UiContractEntry;
using ui::UiContractKind;
using ui::UiResultField;
using ui::UiValueKind;

// What a query gave back, one line per value: its path, then its type (`.1.name:string`); the
// tables too, the result itself first (`:table`).
using ResultRows = std::set<std::string, std::less<>>;

constexpr std::string_view WalkScript = R"(
local function walk(path, value, rows)
  local kind = type(value)
  if kind == "number" and value % 1 == 0 then
    kind = "whole"
  end
  rows[#rows + 1] = path .. ":" .. kind
  if kind == "table" then
    for key, inner in pairs(value) do
      walk(path .. "." .. tostring(key), inner, rows)
    end
  end
end
local shown
function on_show(document)
  shown = document
end
function probe(name)
  local rows = {}
  local ok, result = pcall(queries[name])
  walk(ok and "" or "failed: " .. tostring(result), result, rows)
  shown:get("rows"):set_text(table.concat(rows, "|"))
end
)";

std::vector<const UiContractEntry*> tableQueries() {
  std::vector<const UiContractEntry*> found;
  for (const UiContractEntry& entry : contract::gameUiContract()) {
    if ((entry.kind == UiContractKind::Query || entry.kind == UiContractKind::Action) &&
        entry.value == UiValueKind::Table) {
      found.push_back(&entry);
    }
  }
  return found;
}

// A value for each parameter of a query's signature.
std::string argumentsFor(std::string_view signature) {
  const std::string_view parameters = signature.substr(1, signature.find(')') - 1);
  std::string written;
  for (const auto parameter : std::views::split(parameters, ',')) {
    const std::string_view text{parameter.begin(), parameter.end()};
    if (text.empty()) {
      continue;
    }
    const bool isText = text.contains("string") || text.contains('"');
    written += std::format("{}{}", written.empty() ? "" : ", ", isText ? "\"1\"" : "1");
  }
  return written;
}

std::string probeDocument() {
  std::string queries = "queries = {\n";
  for (const UiContractEntry* query : tableQueries()) {
    queries += std::format("  [\"{0}\"] = function() return {0}({1}) end,\n", query->name,
                           argumentsFor(query->signature));
  }
  return std::format("<rml><head><script>\n{}}}\n{}</script></head><body><p id=\"rows\"/></body>"
                     "</rml>",
                     queries, WalkScript);
}

struct QueryProbe {
  test::GamePackUi game{"en",
                        [](assets::MemoryFileSystem& memory) {
                          memory.addFile("packs/tests/pack.yaml",
                                         "id: tests\nversion: 0.1.0\nlayer: base\npriority: 2\n");
                          memory.addFile("packs/tests/ui/probe/document.rml", probeDocument());
                        },
                        "packs/tests"};

  QueryProbe() {
    game.load("probe", "ui/probe/document");
    game.ui->show("probe");
    game.ui->update();
  }

  [[nodiscard]] ResultRows ask(std::string_view query) const {
    const auto asked =
        game.ui->callScript("probe", "probe", std::vector<std::string>{std::string{query}});
    REQUIRE_MESSAGE(asked.has_value(), asked.error().message);
    ResultRows rows;
    for (const auto row : std::views::split(game.ui->elementText("probe", "rows"), '|')) {
      rows.emplace(row.begin(), row.end());
    }
    return rows;
  }
};

bool typeFits(const UiResultField& field, std::string_view type) {
  switch (field.value) {
  case UiValueKind::Boolean:
    return type == "boolean";
  case UiValueKind::Number:
    return type == "whole" || (type == "number" && !field.whole);
  case UiValueKind::Text:
    return type == "string";
  case UiValueKind::Table:
    return type == "table";
  default:
    return true;
  }
}

// Whether the list at `path` holds only the positions its room allows.
void checkPositions(const ResultRows& rows, const std::string& path, std::uint32_t room,
                    bool fromZero) {
  for (const std::string_view row : rows) {
    if (!row.starts_with(path + ".")) {
      continue;
    }
    std::uint32_t at = 0;
    const std::string_view rest = row.substr(path.size() + 1);
    const auto read = std::from_chars(rest.data(), rest.data() + rest.size(), at);
    const std::uint32_t first = fromZero ? 0U : 1U;
    CAPTURE(row);
    CHECK((read.ec == std::errc{} && at >= first && (room == 0 || at < room + first)));
  }
}

void checkValue(const ResultRows& rows, const UiResultField& field, const std::string& path);

// The record at `path` has every field its schema demands, each with its type, and no other.
void checkRecord(const ResultRows& rows, std::span<const UiResultField> fields,
                 const std::string& path) {
  if (!rows.contains(path + ":table")) {
    return;
  }
  for (const UiResultField& field : fields) {
    const std::string inner = std::format("{}.{}", path, field.name);
    CAPTURE(inner);
    const auto found = rows.lower_bound(inner + ":");
    const bool present = found != rows.end() && found->starts_with(inner + ":");
    CHECK((present || field.optional));
    if (present && field.list) {
      CHECK(*found == inner + ":table");
      checkPositions(rows, inner, field.room, field.fromZero);
      for (std::uint32_t at = 0; at < 5; ++at) {
        checkValue(rows, field, std::format("{}.{}", inner, at));
      }
    } else if (present) {
      checkValue(rows, field, inner);
    }
  }
  for (const std::string_view row : rows) {
    if (row.starts_with(path + ".")) {
      const std::string_view rest = row.substr(path.size() + 1);
      const std::string_view name = rest.substr(0, rest.find_first_of(".:"));
      CAPTURE(row);
      CHECK(std::ranges::contains(fields, name, &UiResultField::name));
    }
  }
}

void checkValue(const ResultRows& rows, const UiResultField& field, const std::string& path) {
  for (const std::string_view row : rows) {
    if (row.starts_with(path + ":")) {
      CAPTURE(row);
      CHECK(typeFits(field, row.substr(path.size() + 1)));
    }
  }
  if (!field.fields.empty()) {
    checkRecord(rows, field.fields, path);
  }
}

void checkQueries(const QueryProbe& probe) {
  for (const UiContractEntry* query : tableQueries()) {
    CAPTURE(query->name);
    const ResultRows rows = probe.ask(query->name);
    const std::string first = rows.empty() ? "" : *rows.begin();
    CAPTURE(first);
    const bool answered = rows.contains(":table");
    CHECK((answered || (query->result.optional && rows.contains(":nil"))));
    if (query->result.list) {
      checkPositions(rows, "", query->result.room, false);
      for (std::uint32_t at = 1; at < 5; ++at) {
        checkRecord(rows, query->result.fields, std::format(".{}", at));
      }
    } else {
      checkRecord(rows, query->result.fields, "");
    }
  }
}

ui::UiValue valueFor(const UiContractEntry& entry, std::string_view text) {
  switch (entry.value) {
  case UiValueKind::Boolean:
    return true;
  case UiValueKind::Number:
    return 2.0;
  default:
    return std::string{text};
  }
}

// The name with its placeholders filled, each from 0 to 3.
std::vector<std::string> filledNames(std::string_view name) {
  std::vector<std::string> names{std::string{name}};
  while (names.front().contains('<')) {
    std::vector<std::string> filled;
    for (const std::string& open : names) {
      const std::size_t from = open.find('<');
      const std::size_t length = open.find('>') + 1 - from;
      for (const char digit : {'0', '1', '2', '3'}) {
        filled.push_back(std::string{open}.replace(from, length, 1, digit));
      }
    }
    names = std::move(filled);
  }
  return names;
}

// Every setting of the contract set.
void fillSettings(ui::Ui& ui, std::string_view text) {
  for (const UiContractEntry& entry : contract::gameUiContract()) {
    if (entry.kind != UiContractKind::Setting && entry.kind != UiContractKind::Option) {
      continue;
    }
    for (const std::string& name : filledNames(entry.name)) {
      ui.setSetting(name, valueFor(entry, text));
    }
  }
}

} // namespace

TEST_CASE("every query that gives a table gives the fields its contract entry says") {
  const QueryProbe probe;
  checkQueries(probe);
  fillSettings(*probe.game.ui, "x");
  checkQueries(probe);
  fillSettings(*probe.game.ui, "1");
  checkQueries(probe);
}

} // namespace dwe::app
