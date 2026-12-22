#pragma once

#include <UiContractKeys.hpp>
#include <UiContractTypes.hpp>
#include <UiValue.hpp>

#include <dwe_ui_backend.h>

#include <cstdint>
#include <functional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::ui {

// The game's values as the C calls take them: to a backend that takes typed values as the kinds the
// contract gives them, to any other as text and doubles.
class ContractCrossing {
public:
  // `texts` says which texts are text keys.
  explicit ContractCrossing(const localization::Catalog* texts = nullptr) : types_{texts} {}

  // Whether the backend takes typed values (DWE_UI_CAP_TYPED_VALUES).
  void setTyped(bool typed) { typed_ = typed; }
  [[nodiscard]] ContractTypes& types() { return types_; }

  [[nodiscard]] dwe_ui_value value(const ContractKind& kind, const dwe_ui_value& value) {
    return typed_ ? types_.typed(kind, value) : value;
  }
  // A screen's arguments and an event's table, by the contract's keys; they borrow the texts. A
  // name the contract does not have is left out, with a warning once.
  [[nodiscard]] std::vector<dwe_ui_field>
  argumentFields(const ContractKeys& keys, std::uint32_t screen, const UiArguments& arguments);
  [[nodiscard]] std::vector<dwe_ui_field> eventFields(const ContractKeys& keys, std::uint16_t event,
                                                      const UiArguments& table);

private:
  void warnUnnamed(std::string_view owner, std::string_view name);

  ContractTypes types_;
  bool typed_ = false;
  std::set<std::string, std::less<>> unnamed_;
};

} // namespace dwe::ui
