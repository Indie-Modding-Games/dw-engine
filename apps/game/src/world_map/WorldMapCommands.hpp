#pragma once

#include <CommandId.hpp>
#include <RouteTable.hpp>
#include <UiValue.hpp>

#include <string_view>

namespace dwe::app {

class WorldMapStage;

// The buttons of the world map's document.
class WorldMapCommands {
public:
  static constexpr std::string_view Name = "world_map";
  static constexpr auto routes() {
    using contract::CommandId;
    using C = WorldMapCommands;
    return routing::commands(routing::on<CommandId::WorldMapTool>(&C::use),
                             routing::on<CommandId::WorldMapLevel>(&C::goToLevel),
                             routing::on<CommandId::WorldMapFilter>(&C::filter),
                             routing::on<CommandId::WorldMapWay>(&C::showWay),
                             routing::on<CommandId::WorldMapResult>(&C::find),
                             routing::on<CommandId::WorldMapWrite>(&C::write),
                             routing::on<CommandId::WorldMapPlayer>(&C::showFriend));
  }

  explicit WorldMapCommands(WorldMapStage& stage) : stage_{&stage} {}

  void use(const ui::UiValue& tool);
  void goToLevel(const ui::UiValue& level);
  void filter(const ui::UiValue& row);
  void showWay(const ui::UiValue& row);
  void find(const ui::UiValue& row);
  void write(const ui::UiValue& letter);
  void showFriend(const ui::UiValue& row);

private:
  WorldMapStage* stage_;
};

} // namespace dwe::app
