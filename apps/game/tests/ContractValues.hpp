#pragma once

#include <Ui.hpp>
#include <UiContract.hpp>
#include <UiContractEntry.hpp>

#include <cstdint>
#include <format>
#include <ranges>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// Values for every entry of the game's UI contract, for the tests that ask all its queries.
namespace dwe::app::test {

inline ui::UiValue valueFor(const ui::UiContractEntry& entry, std::string_view text) {
  switch (entry.value) {
  case ui::UiValueKind::Boolean:
    return true;
  case ui::UiValueKind::Number:
    return 2.0;
  default:
    return std::string{text};
  }
}

// The name with its placeholders filled, each from 0 to 3.
inline std::vector<std::string> filledNames(std::string_view name) {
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
inline void fillSettings(ui::Ui& ui, std::string_view text) {
  for (const ui::UiContractEntry& entry : contract::gameUiContract()) {
    if (entry.kind != ui::UiContractKind::Setting && entry.kind != ui::UiContractKind::Option) {
      continue;
    }
    for (const std::string& name : filledNames(entry.name)) {
      ui.setSetting(name, valueFor(entry, text));
    }
  }
}

// A value for each parameter of a query's or an action's signature: "1" for a text, 1 for another.
inline std::vector<ui::UiValue> argumentsFor(std::string_view signature) {
  const std::string_view parameters = signature.substr(1, signature.find(')') - 1);
  std::vector<ui::UiValue> values;
  for (const auto parameter : std::views::split(parameters, ',')) {
    const std::string_view text{parameter.begin(), parameter.end()};
    if (text.contains("string") || text.contains('"')) {
      values.emplace_back(std::string{"1"});
    } else if (!text.empty()) {
      values.emplace_back(1.0);
    }
  }
  return values;
}

// The same values as a script writes them.
inline std::string writtenArguments(std::string_view signature) {
  std::string written;
  for (const ui::UiValue& value : argumentsFor(signature)) {
    written += std::format("{}{}", written.empty() ? "" : ", ",
                           std::holds_alternative<std::string>(value) ? "\"1\"" : "1");
  }
  return written;
}

} // namespace dwe::app::test
