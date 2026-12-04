#pragma once

#include <CommandId.hpp>
#include <RouteTable.hpp>
#include <dwe/core/error.hpp>
#include <dwe/ui/ui.hpp>

#include <cstddef>
#include <string_view>

#include "UiDemoState.hpp"

namespace dwe::app {

// The commands the demo's menus send: the bag's (with --bag-slots), the technique toggle, the
// partner menu and quit. Lives as long as the router it adds its routes to.
class DemoMenuRoutes {
public:
  static constexpr std::string_view Name = "ui_demo";

  DemoMenuRoutes(ui::Ui& ui, DemoBag* bag, DemoTechniques* techniques)
      : ui_{ui}, bag_{bag}, techniques_{techniques} {}

  static constexpr auto routes() {
    using contract::CommandId;
    constexpr auto withBag = routing::when<&DemoMenuRoutes::hasBag>;
    return routing::commands(
        routing::on<CommandId::BagUse>(&DemoMenuRoutes::useBag, withBag),
        routing::on<CommandId::BagMove>(&DemoMenuRoutes::moveBag, withBag),
        routing::on<CommandId::BagSort>(&DemoMenuRoutes::sortBag, withBag),
        routing::on<CommandId::BagDrop>(&DemoMenuRoutes::dropBag, withBag),
        routing::on<CommandId::PartnerToggleTechnique>(&DemoMenuRoutes::toggleTechnique),
        routing::on<CommandId::OpenPartnerMenu>(&DemoMenuRoutes::openPartnerMenu),
        routing::on<CommandId::Quit>(&DemoMenuRoutes::quit));
  }

  [[nodiscard]] bool hasBag() const { return bag_ != nullptr; }
  [[nodiscard]] bool quitting() const { return quitting_; }

  void useBag();
  void moveBag(const ui::UiValue& value);
  void sortBag(const ui::UiValue& value);
  void dropBag(const ui::UiValue& value);
  void toggleTechnique(const ui::UiValue& value);
  void openPartnerMenu(const ui::UiValue& value);
  void quit() { quitting_ = true; }

private:
  // Publishes the bag a command changed, or logs why it did not.
  void report(contract::CommandId command, const core::Result<void>& changed);

  ui::Ui& ui_;
  DemoBag* bag_;
  DemoTechniques* techniques_;
  bool quitting_ = false;
};

// Logs where the entries of the menu's page are, for scripted clicks.
void logMenuLayout(const ui::Ui& ui);

// What the UI costs the CPU each frame (markers, layout and recording its draws), logged every few
// seconds.
class UiCost {
public:
  void add(double seconds, std::size_t draws);

private:
  static constexpr int ReportFrames = 300;
  double total_ = 0.0;
  double worst_ = 0.0;
  std::size_t draws_ = 0;
  int frames_ = 0;
};

} // namespace dwe::app
