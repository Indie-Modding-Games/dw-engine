#include "contract/ContractText.hpp"

#include <algorithm>

namespace dwe::ui {

std::vector<std::string_view> contractScreens(std::span<const UiContractEntry> contract) {
  std::vector<std::string_view> screens;
  for (const UiContractEntry& entry : contract) {
    if (!std::ranges::contains(screens, entry.screen)) {
      screens.push_back(entry.screen);
    }
  }
  return screens;
}

std::string contractVersionText() {
  return uiApiVersionText(CurrentUiApiVersion);
}

std::string_view contractKindName(UiContractKind kind) {
  switch (kind) {
  case UiContractKind::Setting:
    return "setting";
  case UiContractKind::Command:
    return "command";
  case UiContractKind::Option:
    return "option";
  case UiContractKind::Argument:
    return "argument";
  case UiContractKind::Query:
    return "query";
  case UiContractKind::Action:
    return "action";
  case UiContractKind::Event:
    return "event";
  case UiContractKind::Report:
    return "report";
  case UiContractKind::Function:
    return "function";
  }
  return "";
}

} // namespace dwe::ui
