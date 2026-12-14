#pragma once

#include <CommandId.hpp>
#include <RouteTable.hpp>
#include <Ui.hpp>
#include <UiValue.hpp>

#include <string_view>

#include "core/settings/UserConfig.hpp"
#include "touch_hud/icons/TouchHud.hpp"

namespace dwe::app {

inline constexpr std::string_view TouchLayoutEditorDocument = "touch_layout_editor";

// The touch controls' layout editor (apps/docs/modules/engine/input_touch.md#layout-editor): the
// console panel starts it, its own panel sizes, splits and resets, and Done keeps the layout.
class TouchLayoutController {
public:
  struct Deps {
    ui::Ui& ui;
    touch::TouchHud& hud;
    UserConfig& config;
  };

  static constexpr std::string_view Name = "touch_layout";
  static constexpr auto routes() {
    using contract::CommandId;
    using C = TouchLayoutController;
    return routing::commands(routing::on<CommandId::TouchLayoutEdit>(&C::edit),
                             routing::on<CommandId::TouchLayoutResize>(&C::resize),
                             routing::on<CommandId::TouchLayoutSplit>(&C::split),
                             routing::on<CommandId::TouchLayoutReset>(&C::reset),
                             routing::on<CommandId::TouchLayoutDone>(&C::done));
  }

  explicit TouchLayoutController(const Deps& deps) : deps_{deps} {}
  void edit();
  void resize(const ui::UiValue& steps);
  void split();
  void reset();
  void done();

private:
  Deps deps_;
};

} // namespace dwe::app
