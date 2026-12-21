#pragma once

#include <dwe_ui_backend.h>

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace dwe::ui {

// The contract's names and the keys of dwe_ui_backend.h both ways, from the generated table with
// its names (desktop): `player.chart.3.level` is the entry `player.chart.<n>.level` with index 3.
// An <id> placeholder needs the entry's id set, which the table does not carry yet, so those names
// have no key.
class ContractKeys {
public:
  ContractKeys() = default;
  explicit ContractKeys(const dwe_ui_contract* contract);

  [[nodiscard]] std::optional<dwe_ui_key> key(std::uint8_t kind, std::string_view name) const;
  [[nodiscard]] std::string name(const dwe_ui_key& key) const;
  // A screen's index in the contract's screen list.
  [[nodiscard]] std::optional<std::uint32_t> screen(std::string_view name) const;
  [[nodiscard]] std::string_view screenName(std::uint32_t screen) const;

private:
  struct Pattern {
    std::vector<std::string_view> parts;
    std::uint16_t entry;
  };

  const dwe_ui_contract* contract_ = nullptr;
  std::unordered_map<std::string, std::uint16_t> plain_;
  std::map<std::uint8_t, std::vector<Pattern>> patterns_;
  std::unordered_map<std::uint16_t, const dwe_ui_entry_desc*> entries_;
};

} // namespace dwe::ui
