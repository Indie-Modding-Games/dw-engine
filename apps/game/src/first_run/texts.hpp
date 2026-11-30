#pragma once

#include <dwe/assets/text_table.hpp>
#include <dwe/localization/catalog.hpp>

#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace dwe::app::first_run {

// The screen's texts in one language, from the team's game pack; the reference language fills in
// what it lacks.
class Texts {
public:
  void load(std::string_view language);

  [[nodiscard]] const std::string& language() const { return language_; }

  // The text of a key, or nothing when neither language has it.
  [[nodiscard]] std::optional<std::string>
  find(std::string_view key, std::span<const localization::TextArgument> arguments = {}) const;

  // The text of a key; a missing one shows as its full key.
  [[nodiscard]] std::string
  operator()(std::string_view key,
             std::span<const localization::TextArgument> arguments = {}) const;

private:
  std::string language_;
  assets::TextTable texts_;
  assets::TextTable fallback_;
};

} // namespace dwe::app::first_run
