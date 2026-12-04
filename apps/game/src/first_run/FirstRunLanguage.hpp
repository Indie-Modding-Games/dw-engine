#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/settings/UserSettings.hpp"
#include "language_choice.hpp"
#include "texts.hpp"
#include "touch/ImGuiTouchScroll.hpp"

namespace dwe::app::first_run {

// The first start's language: the step that asks for it on the very first start, the combo that
// changes it later and the saved setting both write.
class FirstRunLanguage {
public:
  explicit FirstRunLanguage(const std::optional<std::string>& commandLine);

  [[nodiscard]] const Texts& texts() const { return texts_; }
  [[nodiscard]] bool choosing() const { return choosing_; }
  // Draws the language step; true once the player picked one.
  [[nodiscard]] bool drawStep();
  void drawCombo();

private:
  void choose(std::string_view code);

  std::optional<std::filesystem::path> settingsFile_;
  UserSettings settings_;
  std::vector<LanguageChoice> choices_;
  Texts texts_;
  bool choosing_ = false;
  bool focus_ = true;
  touch::ImGuiTouchScroll touchScroll_;
};

} // namespace dwe::app::first_run
