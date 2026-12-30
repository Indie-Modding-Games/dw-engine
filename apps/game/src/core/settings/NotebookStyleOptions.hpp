#pragma once

#include <OptionId.hpp>
#include <RouteTable.hpp>

#include <optional>
#include <string>
#include <string_view>

#include "core/settings/OptionContext.hpp"

namespace dwe::app {

// Which of the island notebook's designs is shown (notebook_style; ui/notebook): book when nothing
// is chosen, board or map.
inline constexpr std::string_view NotebookStyleSetting = "notebook_style";

[[nodiscard]] std::string_view notebookStyleName(const std::optional<std::string>& saved);

class NotebookStyleOptions {
public:
  static constexpr std::string_view Name = "notebook_style_options";
  static constexpr auto routes() {
    using contract::OptionId;
    return routing::commands(routing::on<OptionId::NotebookStyle>(&NotebookStyleOptions::change));
  }

  explicit NotebookStyleOptions(const OptionContext& context) : context_{context} {}

  void publish();
  void change(const ui::UiValue& value);

private:
  OptionContext context_;
};

} // namespace dwe::app
