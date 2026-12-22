#pragma once

#include <LocalizationCatalog.hpp>
#include <UiContractLookup.hpp>
#include <UiValue.hpp>

#include <dwe_ui_backend.h>

#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>

namespace dwe::ui {

// The ids of the texts of one kind, from 1 in the order the game names them; 0 is the empty text.
class ContractNames {
public:
  // None when the texts are as many as a UI may name.
  [[nodiscard]] std::optional<std::uint32_t> id(std::string_view text);
  [[nodiscard]] std::optional<std::string_view> text(std::uint32_t id) const;

private:
  std::deque<std::string> texts_;
  std::unordered_map<std::string_view, std::uint32_t> ids_;
};

// The game's numbers and texts as the kinds the contract gives them (text keys, enums, assets,
// whole and fixed point numbers), and a backend's values back.
class ContractTypes {
public:
  explicit ContractTypes(const localization::Catalog* texts) : texts_{texts} {}

  // The value as its kind; as it is when it does not fit it, such as a text that is no text key.
  [[nodiscard]] dwe_ui_value typed(const ContractKind& kind, const dwe_ui_value& value);
  [[nodiscard]] UiValue plain(const ContractKind& kind, const dwe_ui_value& value) const;

  // The ids of TEXTKEY and ASSET values and their texts; none for another kind.
  [[nodiscard]] std::optional<std::uint32_t> id(std::uint32_t kind, std::string_view text);
  [[nodiscard]] std::optional<std::string_view> text(std::uint32_t kind, std::uint32_t id) const;

private:
  const localization::Catalog* texts_;
  ContractNames keys_;
  ContractNames assets_;
};

} // namespace dwe::ui
