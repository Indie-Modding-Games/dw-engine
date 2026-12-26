#include "field_hud.hpp"

#include <ScreenSettings.hpp>

#include <algorithm>
#include <iterator>
#include <utility>

namespace dwe::app {

FieldHud::FieldHud(ui::Ui& ui, const session::GameSession& session,
                   const session::InventoryAdapter* inventory)
    : ui_(&ui), session_(&session), inventory_(inventory) {
  for (const screens::ScreenSetting& label : screens::fieldHudLabelSettings()) {
    ui_->setSetting(label.name, label.value);
  }
}

void FieldHud::update(bool fieldRunning, bool bubbleRuns,
                      std::optional<screens::WindowFraction> partnerBubble,
                      std::int32_t evolvingFrame) {
  publishAlertIcons();
  publishStatus(fieldRunning);
  publishPartner(bubbleRuns && session_->playing(), partnerBubble,
                 session_->playing() ? evolvingFrame : 0);
}

void FieldHud::publishPartner(bool fieldRunning,
                              std::optional<screens::WindowFraction> partnerBubble,
                              std::int32_t evolvingFrame) {
  const screens::FieldPartnerView view =
      screens::fieldPartnerViewOf(partnerBubble, fieldRunning, evolvingFrame);
  if (publishedPartner_ == view) {
    return;
  }
  screens::publish(*ui_, screens::settingsOf(view), screens::FieldPartnerRevisionSetting);
  publishedPartner_ = view;
}

void FieldHud::publishAlertIcons() {
  if (alertIconsPublished_ || inventory_ == nullptr || !inventory_->parts().bag.ready()) {
    return;
  }
  for (const screens::ScreenSetting& icon :
       screens::careAlertIconSettings(inventory_->items(), inventory_->parts().bag.effects())) {
    ui_->setSetting(icon.name, icon.value);
  }
  alertIconsPublished_ = true;
}

void FieldHud::publishStatus(bool fieldRunning) {
  screens::FieldHudView view = published_.value_or(screens::FieldHudView{});
  screens::CareMenuView care = publishedCare_.value_or(screens::CareMenuView{});
  if (session_->playing()) {
    const session::PartnerView partner = session_->care().partnerView();
    view = screens::fieldHudViewOf(session_->clock().time(), partner, fieldRunning);
    const std::int64_t framesPerHour =
        static_cast<std::int64_t>(session_->clock().rules().framesPerMinute) *
        ruleset::MinutesPerHour;
    const bool toilet = partner.conditions.has(game::partner::Condition::NeedsToilet) &&
                        inventory_ != nullptr && inventory_->parts().bag.ready();
    care = screens::careMenuViewOf(partner, framesPerHour,
                                   toilet ? screens::toiletItemOf(inventory_->inventory(),
                                                                  inventory_->items(),
                                                                  inventory_->parts().bag.effects())
                                          : std::nullopt);
  } else {
    view.shown = false;
  }
  if (published_ == view && publishedCare_ == care) {
    return;
  }
  screens::ScreenSettings settings = screens::settingsOf(view);
  std::ranges::move(screens::settingsOf(care), std::back_inserter(settings));
  screens::publish(*ui_, settings, screens::FieldHudRevisionSetting);
  published_ = view;
  publishedCare_ = std::move(care);
}

} // namespace dwe::app
