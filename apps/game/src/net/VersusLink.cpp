#include "net/VersusLink.hpp"

#include "net/CoopLink.hpp"
#include "routes/RouteRun.hpp"
#include "versus/match/VersusScreen.hpp"

namespace dwe::app {

void VersusLink::tick(const input::InputState& input) {
  VersusScreen& versus = screen();
  if (deps_.flow.playing() != nullptr || !versus.active()) {
    return;
  }
  if (input.wasPressed("extra")) {
    versus.pressFinisher();
  }
  versus.tick(deps_.platform.nowSeconds());
  if (const auto won = versus.takeOutcome()) {
    // The online profile's record (settings.yaml).
    OnlineRooms& online = deps_.coop.online();
    online.recordVersus(*won);
    static_cast<void>(online.takeProfileChanged());
    online.profile().store(deps_.config.settings);
    deps_.config.save();
  }
  if (versus.takeClosed()) {
    deps_.title.show();
  }
}

bool VersusLink::onTitle() const {
  return deps_.flow.playing() == nullptr;
}

bool VersusLink::versusOpen() const {
  return onTitle() && feature_->screen().active();
}

bool VersusLink::takes(contract::CommandId id) const {
  return routeTakes(*this, id);
}

void VersusLink::act(contract::CommandId id, const ui::UiValue& value) {
  static_cast<void>(routeCommand(*this, id, value));
}

void VersusLink::open() {
  VersusScreen& versus = screen();
  // The arena draws with the smooth motion setting, as a game does (PlaySession).
  versus.setSmoothMotion(deps_.config.settings.graphics.smoothMotion.value_or(true));
  versus.setBoostedMoves(deps_.config.settings.rules.boostedTechniques.value_or(true));
  if (versus.open()) {
    deps_.title.hide();
  }
}

void VersusLink::play(const std::string& action) {
  screen().act(action);
}

void VersusLink::update(double gameSeconds, float drawAlpha, const GraphicsOptions& graphics) {
  if (deps_.flow.playing() == nullptr) {
    screen().update(gameSeconds, drawAlpha, graphics);
  }
}

bool VersusLink::takesText() {
  return deps_.flow.playing() == nullptr && screen().takesText();
}

} // namespace dwe::app
