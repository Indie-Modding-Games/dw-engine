#include <UiContractEntry.hpp>

#include <format>
#include <vector>

#include "contract/ContractText.hpp"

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

std::string jsonEntry(const UiContractEntry& entry, bool first) {
  std::string extra;
  if (!entry.signature.empty()) {
    extra += std::format(", \"signature\": {}", jsonString(entry.signature));
  }
  if (!entry.source.empty()) {
    extra += std::format(", \"source\": {}", jsonString(entry.source));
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

std::string contractJson(std::span<const UiContractEntry> contract) {
  std::string text =
      std::format("{{\n  \"version\": {},\n  \"screens\": {{", jsonString(contractVersionText()));
  const std::vector<std::string_view> screens = contractScreens(contract);
  for (std::size_t screen = 0; screen < screens.size(); ++screen) {
    text += std::format("{}\n    {}: [", screen == 0 ? "" : ",", jsonString(screens[screen]));
    text += jsonScreen(contract, screens[screen]);
    text += "\n    ]";
  }
  return text + "\n  }\n}\n";
}

} // namespace dwe::ui
