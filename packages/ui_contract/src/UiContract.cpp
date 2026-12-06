#include "UiContract.hpp"

#include <algorithm>

namespace dwe::contract {

bool declaresName(ui::UiContractKind kind, std::string_view name) {
  return std::ranges::any_of(gameUiContract(), [&](const ui::UiContractEntry& entry) {
    return entry.kind == kind && ui::matchesContractName(entry.name, name);
  });
}

} // namespace dwe::contract
