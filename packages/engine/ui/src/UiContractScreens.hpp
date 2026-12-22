#pragma once

#include <dwe_ui_backend.h>

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace dwe::ui {

// The contract's screens by their index in its screen list, and the other names the game knows
// some of them by.
class ContractScreens {
public:
  ContractScreens() = default;
  explicit ContractScreens(const dwe_ui_contract* contract) : contract_{contract} {}

  // Finds a screen by another name too.
  void addName(std::string_view name, std::string_view contractScreen);
  [[nodiscard]] std::optional<std::uint32_t> index(std::string_view name) const;
  [[nodiscard]] std::string_view name(std::uint32_t screen) const;

private:
  const dwe_ui_contract* contract_ = nullptr;
  std::map<std::string, std::uint32_t, std::less<>> names_;
};

} // namespace dwe::ui
