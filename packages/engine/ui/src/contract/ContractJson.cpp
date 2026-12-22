#include <ContractText.hpp>
#include <UiContractEntry.hpp>

#include <format>
#include <vector>

namespace dwe::ui {
namespace {

std::string_view valueKey(UiValueKind value) {
  switch (value) {
  case UiValueKind::None:
    return "none";
  case UiValueKind::Boolean:
    return "boolean";
  case UiValueKind::Number:
    return "number";
  case UiValueKind::Text:
    return "text";
  case UiValueKind::Any:
    return "any";
  case UiValueKind::Table:
    return "table";
  }
  return "";
}

std::string jsonFields(std::span<const UiResultField> fields);

// What a result and a field share: a list, its most items and whether it may be missing.
template <class Shape>
std::string jsonShape(const Shape& shape) {
  std::string text;
  if (shape.list) {
    text += ", \"list\": true";
  }
  if (shape.room != 0) {
    text += std::format(", \"max\": {}", shape.room);
  }
  if (shape.optional) {
    text += ", \"optional\": true";
  }
  return text;
}

std::string jsonField(const UiResultField& field) {
  return std::format("{{\"name\": {}, \"value\": {}{}{}{}{}}}", jsonString(field.name),
                     jsonString(field.whole ? "integer" : valueKey(field.value)), jsonShape(field),
                     field.fromZero ? ", \"first\": 0" : "", field.fields.empty() ? "" : ", ",
                     jsonFields(field.fields));
}

std::string jsonFields(std::span<const UiResultField> fields) {
  if (fields.empty()) {
    return {};
  }
  std::string text = "\"fields\": [";
  for (std::size_t at = 0; at < fields.size(); ++at) {
    text += (at == 0 ? "" : ", ") + jsonField(fields[at]);
  }
  return text + "]";
}

std::string jsonEntry(const UiContractEntry& entry, bool first) {
  std::string extra;
  if (!entry.signature.empty()) {
    extra += std::format(", \"signature\": {}", jsonString(entry.signature));
  }
  if (!entry.source.empty()) {
    extra += std::format(", \"source\": {}", jsonString(entry.source));
  }
  if (!entry.result.fields.empty()) {
    extra += std::format(", \"result\": {{{}{}}}", jsonFields(entry.result.fields),
                         jsonShape(entry.result));
  }
  return std::format("{}\n      {{\"name\": {}, \"kind\": {}, \"value\": {}, \"summary\": {}{}}}",
                     first ? "" : ",", jsonString(entry.name),
                     jsonString(contractKindName(entry.kind)), jsonString(valueKey(entry.value)),
                     jsonString(entry.summary), extra);
}

std::string jsonScreen(std::span<const UiContractEntry> contract, std::string_view screen) {
  std::string text;
  bool first = true;
  for (const UiContractEntry& entry : contract) {
    if (entry.screen == screen) {
      text += jsonEntry(entry, first);
      first = false;
    }
  }
  return text;
}

} // namespace

std::string jsonString(std::string_view text) {
  std::string quoted = "\"";
  for (const char c : text) {
    if (c == '"' || c == '\\') {
      quoted += '\\';
      quoted += c;
    } else if (static_cast<unsigned char>(c) < 0x20) {
      quoted += std::format("\\u{:04x}", static_cast<unsigned>(c));
    } else {
      quoted += c;
    }
  }
  return quoted + '"';
}

std::string contractJson(std::span<const UiContractEntry> contract,
                         std::span<const UiContractScreen> shown) {
  std::string text =
      std::format("{{\n  \"version\": {},\n  \"screens\": {{", jsonString(contractVersionText()));
  const std::vector<std::string_view> screens = contractScreens(contract);
  for (std::size_t screen = 0; screen < screens.size(); ++screen) {
    text += std::format("{}\n    {}: [", screen == 0 ? "" : ",", jsonString(screens[screen]));
    text += jsonScreen(contract, screens[screen]);
    text += "\n    ]";
  }
  text += "\n  }";
  if (!shown.empty()) {
    text += ",\n  \"screens_without_entries\": {";
    for (const UiContractScreen& screen : shown) {
      text += std::format("{}\n    {}: {{\"summary\": {}, \"uses\": {}}}",
                          &screen == shown.data() ? "" : ",", jsonString(screen.name),
                          jsonString(screen.summary), jsonString(screen.uses));
    }
    text += "\n  }";
  }
  return text + "\n}\n";
}

} // namespace dwe::ui
