#include <ContractText.hpp>
#include <UiContractEntry.hpp>

#include <algorithm>
#include <format>
#include <vector>

namespace dwe::ui {
namespace {

std::string_view trimmed(std::string_view text) {
  while (!text.empty() && text.front() == ' ') {
    text.remove_prefix(1);
  }
  while (!text.empty() && text.back() == ' ') {
    text.remove_suffix(1);
  }
  return text;
}

// The parts of a Lua signature at the top level: "(a: number, b: fun(x: table)): boolean, string?"
// splits its parameters at the commas outside parentheses.
std::vector<std::string_view> topLevelParts(std::string_view text) {
  std::vector<std::string_view> parts;
  int depth = 0;
  std::size_t start = 0;
  for (std::size_t at = 0; at < text.size(); ++at) {
    if (text[at] == '(') {
      ++depth;
    } else if (text[at] == ')') {
      --depth;
    } else if (text[at] == ',' && depth == 0) {
      parts.push_back(trimmed(text.substr(start, at - start)));
      start = at + 1;
    }
  }
  if (const std::string_view last = trimmed(text.substr(start)); !last.empty()) {
    parts.push_back(last);
  }
  return parts;
}

struct LuaSignature {
  std::vector<std::string_view> parameters; // "name: type"
  std::vector<std::string_view> results;    // "type"
};

// "(a: number): boolean": the parameters between the first parenthesis and its match, then the
// results after the colon.
LuaSignature luaSignature(std::string_view signature) {
  LuaSignature parts;
  if (!signature.starts_with('(')) {
    return parts;
  }
  int depth = 0;
  std::size_t close = std::string_view::npos;
  for (std::size_t at = 0; at < signature.size(); ++at) {
    if (signature[at] == '(') {
      ++depth;
    } else if (signature[at] == ')' && --depth == 0) {
      close = at;
      break;
    }
  }
  if (close == std::string_view::npos) {
    return parts;
  }
  parts.parameters = topLevelParts(signature.substr(1, close - 1));
  std::string_view rest = trimmed(signature.substr(close + 1));
  if (rest.starts_with(':')) {
    parts.results = topLevelParts(rest.substr(1));
  }
  return parts;
}

std::string_view luaType(UiValueKind value) {
  switch (value) {
  case UiValueKind::None:
    return "nil";
  case UiValueKind::Boolean:
    return "boolean";
  case UiValueKind::Number:
    return "number";
  case UiValueKind::Text:
    return "string";
  case UiValueKind::Any:
    return "any";
  case UiValueKind::Table:
    return "table";
  }
  return "any";
}

// The type of a result's field: "integer", "string[]" or "{ x: number, y: number }".
std::string luaFieldType(const UiResultField& field) {
  std::string type{field.whole ? std::string_view{"integer"} : luaType(field.value)};
  if (!field.fields.empty()) {
    type = "{";
    for (const UiResultField& inner : field.fields) {
      type += std::format("{} {}{}: {}", type == "{" ? "" : ",", inner.name,
                          inner.optional ? "?" : "", luaFieldType(inner));
    }
    type += " }";
  }
  if (field.list) {
    return field.fromZero ? std::format("table<integer, {}>", type) : type + "[]";
  }
  return type;
}

// The class of a query's rows: BagSlot for bag.slot.
std::string resultClassName(std::string_view query) {
  std::string name;
  bool starts = true;
  for (const char c : query) {
    if (c == '.' || c == '_') {
      starts = true;
      continue;
    }
    name += starts && c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c;
    starts = false;
  }
  return name;
}

std::string resultClassStub(const UiContractEntry& entry) {
  if (entry.result.fields.empty()) {
    return {};
  }
  std::string text = std::format("\n---@class {}\n", resultClassName(entry.name));
  for (const UiResultField& field : entry.result.fields) {
    text += std::format("---@field {}{} {}\n", field.name, field.optional ? "?" : "",
                        luaFieldType(field));
  }
  return text;
}

// A result of a signature, its table named by the class of the query's rows.
std::string resultType(const UiContractEntry& entry, std::string_view result) {
  constexpr std::string_view Table = "table";
  if (entry.result.fields.empty() || !result.starts_with(Table)) {
    return std::string{result};
  }
  return std::format("{}{}{}", resultClassName(entry.name), entry.result.list ? "[]" : "",
                     result.substr(Table.size()));
}

bool isFunctionKind(UiContractKind kind) {
  return kind == UiContractKind::Function || kind == UiContractKind::Query ||
         kind == UiContractKind::Action;
}

// The stub of one function: its summary, @param and @return lines and an empty body.
std::string luaFunctionStub(const UiContractEntry& entry) {
  std::string text = resultClassStub(entry) + std::format("\n--- {}\n", entry.summary);
  const LuaSignature signature = luaSignature(entry.signature);
  std::string names;
  for (const std::string_view parameter : signature.parameters) {
    const std::size_t colon = parameter.find(':');
    const std::string_view name = trimmed(parameter.substr(0, colon));
    const std::string_view type = colon == std::string_view::npos
                                      ? std::string_view{"any"}
                                      : trimmed(parameter.substr(colon + 1));
    text += std::format("---@param {} {}\n", name, type);
    names += names.empty() ? std::string{name} : std::format(", {}", name);
  }
  for (const std::string_view result : signature.results) {
    text += std::format("---@return {}\n", resultType(entry, result));
  }
  return text + std::format("function {}({}) end\n", entry.name, names);
}

// A global: a field (document_name) or a function (t, on_show).
std::string globalStub(const UiContractEntry& entry) {
  return entry.signature.empty() ? std::format("\n--- {}\n---@type {}\n{} = nil\n", entry.summary,
                                               luaType(entry.value), entry.name)
                                 : luaFunctionStub(entry);
}

// Whether an entry is a read-only field of a class (Element.id).
bool isFieldOf(const UiContractEntry& field, std::string_view table) {
  return field.kind == UiContractKind::Function && field.signature.empty() &&
         field.name.starts_with(table) && field.name.size() > table.size() &&
         field.name[table.size()] == '.';
}

// A table the first time an entry names it: a namespace, or a class with its read-only fields (its
// methods follow as their entries come).
std::string tableStub(std::string_view table, std::span<const UiContractEntry> contract) {
  if (table.front() < 'A' || table.front() > 'Z') {
    return std::format("\n{} = {{}}\n", table);
  }
  std::string text = std::format("\n---@class {}\n", table);
  for (const UiContractEntry& field : contract) {
    if (isFieldOf(field, table)) {
      text += std::format("---@field {} {} {}\n", field.name.substr(table.size() + 1),
                          luaType(field.value), field.summary);
    }
  }
  return text + std::format("local {} = {{}}\n", table);
}

// The stubs of one function entry; `tables` holds the tables already declared.
std::string entryStubs(const UiContractEntry& entry, std::span<const UiContractEntry> contract,
                       std::vector<std::string_view>& tables) {
  const std::size_t separator = entry.name.find_first_of(".:");
  if (separator == std::string_view::npos) {
    return globalStub(entry);
  }
  std::string text;
  const std::string_view table = entry.name.substr(0, separator);
  if (!std::ranges::contains(tables, table)) {
    tables.push_back(table);
    text += tableStub(table, contract);
  }
  if (!entry.signature.empty()) {
    text += luaFunctionStub(entry);
  }
  return text;
}

std::string eventNamesAlias(std::span<const UiContractEntry> contract) {
  std::string text = "\n---@alias UiEventName string\n";
  for (const UiContractEntry& entry : contract) {
    if (entry.kind == UiContractKind::Event) {
      text += std::format("---| \"{}\" {}\n", entry.name, entry.summary);
    }
  }
  return text;
}

} // namespace

std::string contractLuaStubs(std::span<const UiContractEntry> contract) {
  std::string text = std::format(
      "---@meta\n-- The UI API {} (apps/docs/modding/ui-api.md) for the Lua language server. The game\n"
      "-- tests write it with DWE_WRITE_API_DOC=1: do not edit it by hand.\n",
      contractVersionText());
  std::vector<std::string_view> tables;
  for (const std::string_view screen : contractScreens(contract)) {
    for (const UiContractEntry& entry : contract) {
      if (entry.screen == screen && isFunctionKind(entry.kind)) {
        text += entryStubs(entry, contract, tables);
      }
    }
  }
  return text + eventNamesAlias(contract);
}

} // namespace dwe::ui
