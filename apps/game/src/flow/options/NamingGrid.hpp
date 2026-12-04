#pragma once

#include <dwe/screens/screen_settings.hpp>
#include <dwe/ui/ui.hpp>

#include <glm/vec2.hpp>

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "flow/options/NamingTypes.hpp"
#include "new_game_scene_rules.hpp"

namespace dwe::app {

// The naming box's letters: the language's pages (an engine addition) around the ruleset's rows,
// two sides of `columns` letters each, and the page shown.
class NamingGrid {
public:
  NamingGrid(ui::Ui& ui, const NamingRules& rules) : ui_(&ui), rules_(&rules) {}

  // The pages for the UI's language, from the first.
  void choosePages();
  // The next or previous page; false with a single page.
  bool turnPage(int step);
  [[nodiscard]] std::string letterAt(std::size_t side, std::size_t row, std::size_t column) const;
  // Whether a letter may be written: any page's, and in the languages that type through an input
  // method any Chinese, Japanese or Korean character the fonts draw.
  [[nodiscard]] bool knows(std::string_view letter) const;
  [[nodiscard]] bool joinsHangul() const { return joinsHangul_; }
  [[nodiscard]] std::size_t sideRows() const { return rules_->rows.size() / 2; }
  [[nodiscard]] std::size_t columns() const { return rules_->columns; }
  // The cell or button under a window point, as the document was last laid out.
  [[nodiscard]] std::optional<NamingSpot> spotAt(glm::vec2 point) const;
  // The page arrow under a window point: -1 or 1.
  [[nodiscard]] std::optional<int> arrowAt(glm::vec2 point) const;
  // The pages and the letters of the page shown, as naming_box.* settings.
  void addPageSettings(screens::ScreenSettings& settings) const;
  void addCellSettings(screens::ScreenSettings& settings) const;

private:
  struct Page {
    std::string_view name;
    const std::vector<std::string>* rows = nullptr;
  };

  [[nodiscard]] bool under(const std::string& id, glm::vec2 point) const;

  ui::Ui* ui_;
  const NamingRules* rules_;
  std::vector<Page> pages_;
  std::size_t page_ = 0;
  bool typedBeyondPages_ = false;
  bool joinsHangul_ = false;
};

// The letters of a text: one UTF-8 character each.
[[nodiscard]] std::vector<std::string> namingLettersOf(std::string_view text);

} // namespace dwe::app
