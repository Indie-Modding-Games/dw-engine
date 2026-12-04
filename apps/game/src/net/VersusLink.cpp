#include "net/VersusLink.hpp"

#include "net/CoopLink.hpp"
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

bool VersusLink::takes(contract::CommandId id) const {
  return deps_.flow.playing() == nullptr &&
         (id == contract::CommandId::Versus || feature_->screen().active());
}

bool VersusLink::handle(const ui::UiCommand& command) {
  if (deps_.flow.playing() != nullptr) {
    return false;
  }
  VersusScreen& versus = screen();
  if (command.name == VersusCommand) {
    // The arena draws with the smooth motion setting, as a game does (PlaySession).
    versus.setSmoothMotion(deps_.config.settings.graphics.smoothMotion.value_or(true));
    versus.setBoostedMoves(deps_.config.settings.rules.boostedTechniques.value_or(true));
    if (versus.open()) {
      deps_.title.hide();
    }
    return true;
  }
  return versus.handle(command);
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
