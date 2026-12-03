#pragma once

#include <dwe/ui/ui_types.hpp>

#include <optional>
#include <string>
#include <string_view>

#include "placement.hpp"

namespace Rml {
class Element;
} // namespace Rml

namespace dwe::ui {

// The DS format's halves (apps/docs/architecture/ui.md, «The DS format»): the menus (the modal screens
// and the panel's home) go to the lower one, the rest to the upper.
class SplitLayout {
public:
  void setSplit(const ScreenSplit& split) { split_ = split; }
  void setPanelHome(std::string_view name) { panelHome_ = name; }
  void setTouchFan(bool open) { touchFan_ = open; }

  // `placed` is where the document was put last, so only a change costs anything.
  void apply(Rml::Element& document, std::string_view name, bool modal, int windowWidth,
             std::optional<Placement>& placed) const;

private:
  [[nodiscard]] bool active() const { return split_.panelHeight > 0; }
  [[nodiscard]] std::optional<Placement> placementOf(std::string_view name, bool modal,
                                                     int windowWidth) const;
  static void setFlag(Rml::Element& element, std::string_view attribute, bool on);
  static void place(Rml::Element& element, const std::optional<Placement>& placement);

  ScreenSplit split_;
  std::string panelHome_;
  bool touchFan_ = false;
};

} // namespace dwe::ui
