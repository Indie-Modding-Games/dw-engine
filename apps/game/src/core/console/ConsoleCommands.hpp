#pragma once

#include <OptionId.hpp>
#include <ScriptVm.hpp>
#include <Ui.hpp>

#include <optional>
#include <string>
#include <vector>

#include "core/settings/SettingsApply.hpp"
#include "core/ui/UiShell.hpp"
#include "flow/PlayFlow.hpp"

namespace dwe::app {

// The console's and the routes' option commands (text_font, hd_scenery, the graphics rows,
// battle_speed, ui_addon, shop_job_mode, need_bubble_style, battle_system, ui_skin): kept as they
// come and applied between frames, like a menu's command, so the UI never changes while a frame
// draws it.
class ConsoleCommands {
public:
  void bind(script::ScriptVm& scripts);
  void apply(UiShell& ui, SettingsApply& settings, PlayFlow& flow);

private:
  struct GraphicsChange {
    contract::OptionId option;
    ui::UiValue value;
  };

  void applyUi(UiShell& ui);

  std::optional<std::string> textFont_;
  std::optional<bool> hdScenery_;
  std::optional<bool> livingMaps_;
  std::optional<bool> cameraDepth_;
  std::vector<GraphicsChange> graphics_;
  std::optional<std::string> battleSpeed_;
  std::optional<std::string> uiAddon_;
  std::optional<std::string> shopJobMode_;
  std::optional<std::string> needBubbleStyle_;
  std::optional<std::string> battleSystem_;
  std::optional<std::string> uiSkin_;
};

} // namespace dwe::app
