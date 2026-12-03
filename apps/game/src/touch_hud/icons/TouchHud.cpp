#include "TouchHud.hpp"

#include <dwe/core/log.hpp>
#include <dwe/core/message.hpp>
#include <dwe/input/touch/controls/menu_action_buttons.hpp>
#include <dwe/input/touch/controls/touch_pad.hpp>

#include <glm/vec4.hpp>

#include <algorithm>
#include <cstddef>
#include <utility>
#include <variant>

#include "android/device_sensors.hpp"
#include "android/haptics.hpp"
#include "ds_panel/ds_panel.hpp"
#include "launcher_choices/launcher_choices.hpp"
#include "messages.hpp"
#include "partner_menu.hpp"
#include "play_session.hpp"
#include "touch/fan_command_routes.hpp"
#include "touch/finger_events.hpp"
#include "touch/touch_action_rules.hpp"
#include "touch/touch_icons.hpp"

namespace dwe::app::touch {

namespace {

#ifdef __ANDROID__
constexpr bool TouchPlatform = true;
#else
constexpr bool TouchPlatform = false;
#endif

using input::touch::TouchAction;
using input::touch::TouchControls;

TouchActionScene sceneOf(const ui::Ui& ui, const PlaySession* play) {
  TouchActionScene scene{.menuOpen = ui.capturesInput()};
  if (play == nullptr) {
    return scene;
  }
  scene.playing = true;
  scene.training = play->training();
  scene.battle = play->battleScreen().active();
  scene.fishing = play->fishing();
  scene.interaction = play->scene().field().interaction();
  return scene;
}

ui::UiCommand uiCommandOf(std::string name) {
  const auto route =
      std::ranges::find(FanCommandRoutes, std::string_view{name}, &FanCommandRoute::fanCommand);
  if (route == FanCommandRoutes.end()) {
    return ui::UiCommand{.name = std::move(name), .value = {}};
  }
  return ui::UiCommand{.name = std::string{OpenPartnerMenuCommand},
                       .value = std::string{PartnerMenuShortcutPrefix} +
                                std::string{route->partnerMenuPage}};
}

} // namespace

TouchHud::TouchHud(render::Renderer& renderer, const assets::VirtualFileSystem& files,
                   const UserSettings& settings)
    : controls_(android::hapticTick) {
  if constexpr (!TouchPlatform) {
    return;
  }
  controls_.setScale(static_cast<float>(touchScalePercent(settings.touchScale)) / PercentScale);
  controls_.setOpacityScale(static_cast<float>(touchOpacityPercent(settings.touchOpacity)) /
                            PercentScale);
  auto made = TouchControlsDrawer::create(renderer, controls_);
  if (!made) {
    core::logWarning("{}",
                     core::formatMessage(messages::TouchControlsUnavailable, made.error().message));
    return;
  }
  drawer_.emplace(std::move(*made));
  if (auto frame = TouchControlsDrawer::create(renderer, controls_)) {
    dsFrameDrawer_.emplace(std::move(*frame));
    dsFrameDrawer_->setFrameOnly(true);
  }
  icons_ = loadTouchIcons(renderer, files);
  if (icons_) {
    drawer_->setIcons(icons_->base());
  }
}

void TouchHud::prepare(const TouchFrameStart& frame) {
  if (!drawer_) {
    return;
  }
  const input::touch::DsLayout& ds = frame.ds.layout();
  controls_.setArea(frame.ds.open() ? glm::vec4{0.0F, static_cast<float>(ds.panelTop),
                                                static_cast<float>(frame.window.width),
                                                static_cast<float>(ds.panelHeight)}
                                    : glm::vec4{0.0F});
  drawer_->setDsLayout(ds);
  checkBattery(*drawer_, frame.nowSeconds);
  if (dsFrameDrawer_) {
    dsFrameDrawer_->setDsLayout(ds);
  }
  if (!announced_) {
    frame.events.push_back(TouchControls::connected());
    announced_ = true;
  }
  controls_.layout(static_cast<float>(frame.window.width), static_cast<float>(frame.window.height));
}

void TouchHud::handleRaw(const SDL_Event& raw, std::vector<platform::Event>& events) {
  if (!visible()) {
    return;
  }
  if (const auto finger = fingerEventOf(raw)) {
    controls_.handle(*finger, events);
  }
}

void TouchHud::update(const TouchFrame& frame) {
  if (!drawer_) {
    return;
  }
  releaseHeldPointer(frame.events);
  hideForRealGamepad(*drawer_, frame.input, frame.events);
  feedScene(*drawer_, frame);
  sendCommands(frame.play);
}

std::span<render::Drawer* const> TouchHud::screenLayers(render::Drawer& ui, bool movie) {
  std::size_t count = 0;
  if (dsFrameDrawer_) {
    layers_.at(count++) = &*dsFrameDrawer_;
  }
  if (!movie) {
    layers_.at(count++) = &ui;
  }
  if (drawer_) {
    layers_.at(count++) = &*drawer_;
  }
  return std::span<render::Drawer* const>{layers_}.first(count);
}

void TouchHud::checkBattery(TouchControlsDrawer& drawer, double nowSeconds) {
  if (batteryCheckedAt_ && nowSeconds - *batteryCheckedAt_ <= BatteryCheckSeconds) {
    return;
  }
  batteryCheckedAt_ = nowSeconds;
  drawer.setBattery(android::batteryState());
}

void TouchHud::releaseHeldPointer(std::vector<platform::Event>& events) {
  if (controls_.holdsFinger()) {
    std::erase_if(events, [](const platform::Event& event) {
      return std::holds_alternative<platform::MouseMoved>(event) ||
             std::holds_alternative<platform::MouseButtonChanged>(event);
    });
  }
  if (std::ranges::any_of(events, [](const platform::Event& event) {
        return std::holds_alternative<platform::FocusLost>(event);
      })) {
    std::vector<platform::Event> ignored;
    controls_.releaseAll(ignored);
  }
}

void TouchHud::hideForRealGamepad(TouchControlsDrawer& drawer, const input::InputState& input,
                                  std::vector<platform::Event>& events) {
  const bool realGamepad = std::ranges::any_of(
      input.gamepads(), [](const auto& pad) { return pad.id != input::touch::TouchPadId; });
  if (realGamepad && drawer.visible()) {
    std::vector<platform::Event> released;
    controls_.releaseAll(released);
    events.insert(events.end(), released.begin(), released.end());
  }
  drawer.setVisible(!realGamepad);
}

void TouchHud::followSkin(TouchControlsDrawer& drawer, std::string_view skin) {
  if (!icons_ || skin == iconsSkin_) {
    return;
  }
  iconsSkin_ = skin;
  core::logInfo("{}",
                core::formatMessage(messages::TouchSkinIcons, iconsSkin_,
                                    icons_->hasOwn(iconsSkin_) ? messages::TouchSkinOwnIcons
                                                               : messages::TouchConceptIcons));
  drawer.setIcons(icons_->forSkin(iconsSkin_));
}

void TouchHud::feedScene(TouchControlsDrawer& drawer, const TouchFrame& frame) {
  const TouchActionScene scene = sceneOf(frame.ui, frame.play);
  const TouchAction action = touchActionFor(scene);
  followSkin(drawer, frame.ui.skin());
  controls_.setAction(action);
  controls_.setMenuOpen(scene.menuOpen);
  controls_.setMenuActions(
      input::touch::menuActionButtons(frame.input.actionMap(), frame.ui.promptActions()));
  controls_.setBattle(scene.battle);
  controls_.setCareShown(scene.playing && !scene.training && !scene.battle && !scene.menuOpen &&
                         action != TouchAction::Fish);
}

void TouchHud::sendCommands(PlaySession* play) {
  for (std::string& name : controls_.takeCommands()) {
    if (play != nullptr) {
      static_cast<void>(play->handle(uiCommandOf(std::move(name))));
    }
  }
}

} // namespace dwe::app::touch
