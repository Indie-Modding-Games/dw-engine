#include "control_visibility.hpp"

#include <array>
#include <utility>

namespace dwe::input::touch {
namespace {

using Visibility = bool (*)(const Control&, const ControlScene&);

bool hubVisible(const Control& /*control*/, const ControlScene& scene) {
  return !(scene.inPanel && scene.careShown);
}

bool backVisible(const Control& /*control*/, const ControlScene& scene) {
  return scene.fanOpen || !scene.careShown;
}

bool bubbleVisible(const Control& /*control*/, const ControlScene& scene) {
  return scene.careShown && scene.action != TouchAction::Praise && !scene.fanOpen;
}

bool fightBagVisible(const Control& /*control*/, const ControlScene& scene) {
  return scene.battle;
}

bool pillVisible(const Control& /*control*/, const ControlScene& scene) {
  return !(scene.panelMenu || scene.inPanel);
}

bool menuActionVisible(const Control& control, const ControlScene& scene) {
  return control.slot < scene.menuActions && !scene.careShown && !scene.battle && !scene.inPanel;
}

bool fanItemVisible(const Control& /*control*/, const ControlScene& scene) {
  return scene.fanOpen && scene.careShown && !scene.inPanel;
}

constexpr std::array<Visibility, 8> VisibilityByKind{
    hubVisible,  backVisible, bubbleVisible,     fightBagVisible,
    pillVisible, pillVisible, menuActionVisible, fanItemVisible,
};
static_assert(VisibilityByKind.size() == std::to_underlying(ControlKind::FanItem) + 1U,
              "one visibility per ControlKind, in its order");

} // namespace

bool controlVisible(const Control& control, const ControlScene& scene) {
  if (scene.ownButtons && !scene.inPanel) {
    return false;
  }
  return VisibilityByKind.at(std::to_underlying(control.kind))(control, scene);
}

} // namespace dwe::input::touch
