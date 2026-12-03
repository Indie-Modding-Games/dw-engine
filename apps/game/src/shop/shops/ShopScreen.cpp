#include "ShopScreen.hpp"

#include <dwe/screens/screen_settings.hpp>

#include <string_view>

#include "ShopPresenter.hpp"

namespace dwe::app {
namespace {

constexpr std::string_view Revision = "shop.revision";

} // namespace

bool ShopScreen::holdsPause() const {
  const ShopPhase phase = flow_.visit().phase;
  return phase == ShopPhase::List || phase == ShopPhase::Description;
}

void ShopScreen::press(const input::InputState& input) {
  // While the shop holds pause, the UI hands both pause and the menu button (Tab, the pad's top
  // button) to the document as `menu`, which it then ignores in the list and the description: the
  // two are told apart here. The menu button keeps working as a cancel, as it does in the other
  // phases.
  flow_.press(input.wasPressed("pause") && !input.wasPressed("menu"), input.wasPressed("menu"));
}

void ShopScreen::update() {
  const ShopScreenDesc& desc = flow_.desc();
  if (desc.shop == nullptr) {
    return;
  }
  if (!flow_.active() && desc.shop->visit()) {
    flow_.start();
  }
  if (flow_.active()) {
    screens::publish(*desc.ui, shopSettings(desc, flow_.visit()), Revision);
  }
}

} // namespace dwe::app
