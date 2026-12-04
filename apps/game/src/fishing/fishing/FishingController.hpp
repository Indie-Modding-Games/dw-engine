#pragma once

#include <CommandId.hpp>
#include <RouteTable.hpp>
#include <dwe/session/fishing_adapter.hpp>
#include <dwe/session/inventory_adapter.hpp>
#include <dwe/ui/ui.hpp>

#include <string_view>
#include <vector>

#include "FishingNotices.hpp"

namespace dwe::app {

inline constexpr std::string_view FishingBaitDocument = "fishing_bait";

// The fishing's commands: the pause menu's fish, the bait menu's choice and the notices' answer.
// It keeps the bait menu's rows and the notices.
class FishingController {
public:
  static constexpr std::string_view Name = "fishing";

  // The adapters and the UI must outlive the controller.
  FishingController(session::FishingAdapter& fishing, const session::InventoryAdapter& inventory,
                    ui::Ui& ui)
      : fishing_(&fishing), inventory_(&inventory), ui_(&ui), notices_(ui) {}

  static constexpr auto routes() {
    using contract::CommandId;
    return routing::commands(
        routing::on<CommandId::Fish>(&FishingController::fish),
        routing::on<CommandId::ChooseBait>(&FishingController::chooseBait),
        routing::on<CommandId::NoBait>(&FishingController::noBait),
        routing::on<CommandId::FishingNoticeOk>(&FishingController::answer,
                                                routing::when<&FishingController::noticeShown>));
  }

  // Whether the player fishes or reads a fishing notice.
  [[nodiscard]] bool active() const;
  [[nodiscard]] bool noticeShown() const { return notices_.shown(); }
  [[nodiscard]] FishingNotices& notices() { return notices_; }
  // FISH_openBaitMenu: the bag's food, one row per slot in the bag's order (session::baitRows).
  void openBaitMenu();

private:
  // initializeFishing: the rod comes out when the map's water is ready.
  void fish();
  // FISH_closeBaitMenu with the row picked, or with none.
  void chooseBait(const ui::UiValue& value);
  void noBait();
  void answer() { notices_.answer(); }

  session::FishingAdapter* fishing_;
  const session::InventoryAdapter* inventory_;
  ui::Ui* ui_;
  std::vector<game::inventory::Stack> baits_;
  FishingNotices notices_;
};

} // namespace dwe::app
