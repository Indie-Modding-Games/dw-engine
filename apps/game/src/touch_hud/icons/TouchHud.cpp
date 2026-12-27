#include "TouchHud.hpp"

#include <CommandId.hpp>
#include <CommandRouter.hpp>
#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <TouchMenuActionButtons.hpp>
#include <TouchPad.hpp>

#include <glm/vec4.hpp>

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "core/ui/Messages.hpp"
#include "ds_panel/ds_panel.hpp"
#include "launcher_choices/launcher_choices.hpp"
#include "partner/menu/PartnerMenu.hpp"
#include "platform/android/DeviceSensors.hpp"
#include "platform/android/Haptics.hpp"
#include "play/session/PlaySession.hpp"
#include "touch/HudTapTargets.hpp"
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

TouchActionScene sceneOf(const ui::UiFrame& ui, const PlaySession* play) {
  TouchActionScene scene{.menuOpen = ui.capturesInput()};
  if (play == nullptr) {
    return scene;
  }
  scene.playing = true;
  scene.training = play->training();
  scene.battle = play->battleScreen().active();
  scene.fishing = play->fishing();
  scene.interaction = play->scene().field().triggers().talk().interaction();
  return scene;
}

bool saysOwn(const TouchFrame& frame, std::string_view report) {
  return frame.ui.reported(report) == ui::UiValue{std::string{"own"}};
}

bool cardTableOpen(const ui::UiFrame& ui) {
  const ui::UiValue view = ui.setting("card_duel.view");
  return view != ui::UiValue{} && view != ui::UiValue{std::string{"closed"}};
}

// <screen>.fingers: the document's own buttons, its close one too.
bool screenHasOwnButtons(const TouchFrame& frame) {
  if (cardTableOpen(frame.ui) && saysOwn(frame, "card_duel.fingers")) {
    return true;
  }
  return frame.play != nullptr && frame.play->mapOpen() && saysOwn(frame, "world_map.fingers");
}

std::optional<ui::UiCommand> uiCommandOf(std::string_view fanCommand) {
  const auto route = std::ranges::find(FanCommandRoutes, fanCommand, &FanCommandRoute::fanCommand);
  if (route == FanCommandRoutes.end()) {
    return std::nullopt;
  }
  ui::UiValue value;
  if (!route->partnerMenuPage.empty()) {
    value = std::string{PartnerMenuShortcutPrefix} + std::string{route->partnerMenuPage};
  }
  return ui::UiCommand{.name = std::string{contract::commandName(route->command)},
                       .value = std::move(value)};
}

constexpr double BatteryCheckSeconds = 5.0;
constexpr float PercentScale = 100.0F;

void checkBattery(TouchControlsDrawer& drawer, std::optional<double>& checkedAt,
                  double nowSeconds) {
  if (checkedAt && nowSeconds - *checkedAt <= BatteryCheckSeconds) {
    return;
  }
  checkedAt = nowSeconds;
  drawer.setBattery(android::batteryState());
}

void releaseHeldPointer(TouchControls& controls, std::vector<platform::Event>& events) {
  controls.claimPointer(events);
  if (std::ranges::any_of(events, [](const platform::Event& event) {
        return std::holds_alternative<platform::FocusLost>(event);
      })) {
    std::vector<platform::Event> ignored;
    controls.releaseAll(ignored);
  }
}

void hideForRealGamepad(TouchControls& controls, TouchControlsDrawer& drawer,
                        const input::InputState& input, std::vector<platform::Event>& events) {
  const bool realGamepad = std::ranges::any_of(input.devices().gamepads(), [](const auto& pad) {
    return pad.id != input::touch::TouchPadId;
  });
  if (realGamepad && drawer.visible()) {
    std::vector<platform::Event> released;
    controls.releaseAll(released);
    events.insert(events.end(), released.begin(), released.end());
  }
  drawer.setVisible(!realGamepad);
}

void followSkin(TouchControlsDrawer& drawer, const std::optional<TouchIconCatalog>& icons,
                std::string& iconsSkin, std::string_view skin) {
  if (!icons || skin == iconsSkin) {
    return;
  }
  iconsSkin = skin;
  core::logInfo("{}", core::formatMessage(messages::TouchSkinIcons, iconsSkin,
                                          icons->hasOwn(iconsSkin) ? messages::TouchSkinOwnIcons
                                                                   : messages::TouchConceptIcons));
  drawer.setIcons(icons->forSkin(iconsSkin));
}

void feedScene(TouchControls& controls, const TouchFrame& frame) {
  const TouchActionScene scene = sceneOf(frame.ui, frame.play);
  const TouchAction action = touchActionFor(scene);
  controls.setScene({.action = action,
                     .careShown = scene.playing && !scene.training && !scene.battle &&
                                  !scene.menuOpen && action != TouchAction::Fish,
                     .battle = scene.battle,
                     .menuOpen = scene.menuOpen,
                     .ownButtons = screenHasOwnButtons(frame),
                     .menuActions = input::touch::menuActionButtons(frame.input.controls().touch(),
                                                                    frame.ui.promptActions()),
                     .screenButtons = scene.playing && !scene.menuOpen
                                          ? hudTapTargets(frame.ui)
                                          : std::vector<input::touch::ScreenButton>{}});
}

void sendCommands(TouchControls& controls, const TouchFrame& frame) {
  for (const std::string& name : controls.takeCommands()) {
    const std::optional<ui::UiCommand> command = uiCommandOf(name);
    if (frame.play != nullptr && command) {
      static_cast<void>(frame.router.route(*command));
    }
  }
}

} // namespace

input::touch::TouchSizing touchSizing(const UserSettings& settings) {
  return {.scale = static_cast<float>(touchScalePercent(settings.app.touchScale)) / PercentScale,
          .opacity =
              static_cast<float>(touchOpacityPercent(settings.app.touchOpacity)) / PercentScale};
}

TouchHud::TouchHud(render::Renderer& renderer, const assets::VirtualFileSystem& files,
                   const UserSettings& settings)
    : controls_(android::hapticTick) {
  if constexpr (!TouchPlatform) {
    return;
  }
  controls_.frame().setSizing(touchSizing(settings));
  if (settings.app.touchLayout) {
    if (const auto tweaks = input::touch::parseTweaks(*settings.app.touchLayout)) {
      controls_.frame().setTweaks(*tweaks);
    } else {
      core::logWarning("touch: the saved layout does not read; using the fixed one");
    }
  }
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
  icons_.catalog = loadTouchIcons(renderer, files);
  if (icons_.catalog) {
    drawer_->setIcons(icons_.catalog->base());
  }
}

void TouchHud::prepare(const TouchFrameStart& frame) {
  if (!drawer_) {
    return;
  }
  const input::touch::DsLayout& ds = frame.ds.layout();
  const platform::SafeInsets& safe = frame.safeInsets;
  controls_.frame().setArea(frame.ds.open() ? glm::vec4{0.0F, static_cast<float>(ds.panelTop),
                                                        static_cast<float>(frame.window.width),
                                                        static_cast<float>(ds.panelHeight)}
                                            : glm::vec4{0.0F},
                            {static_cast<float>(safe.left), static_cast<float>(safe.top),
                             static_cast<float>(safe.right), static_cast<float>(safe.bottom)});
  drawer_->setDsLayout(ds);
  checkBattery(*drawer_, batteryCheckedAt_, frame.nowSeconds);
  if (dsFrameDrawer_) {
    dsFrameDrawer_->setDsLayout(ds);
  }
  if (!announced_) {
    frame.events.push_back(input::touch::touchPadConnected());
    announced_ = true;
  }
  const glm::vec2 window{static_cast<float>(frame.window.width),
                         static_cast<float>(frame.window.height)};
  controls_.layout(window.x, window.y);
  edit_.frame(window);
}

void TouchHud::handleRaw(const SDL_Event& raw, std::vector<platform::Event>& events) {
  if (!visible()) {
    return;
  }
  if (const auto finger = fingerEventOf(raw)) {
    if (edit_.active()) {
      edit_.finger(*finger);
      return;
    }
    controls_.handle(*finger, events);
  }
}

void TouchHud::update(const TouchFrame& frame) {
  if (!drawer_) {
    return;
  }
  releaseHeldPointer(controls_, frame.events);
  hideForRealGamepad(controls_, *drawer_, frame.input, frame.events);
  followSkin(*drawer_, icons_.catalog, icons_.skin, frame.ui.skin());
  if (edit_.active()) {
    if (edit_.dragging()) {
      std::erase_if(frame.events, [](const platform::Event& event) {
        return std::holds_alternative<platform::MouseMoved>(event) ||
               std::holds_alternative<platform::MouseButtonChanged>(event);
      });
    }
    controls_.setScene({.action = TouchAction::Talk,
                        .careShown = true,
                        .battle = false,
                        .menuOpen = false,
                        .menuActions = {}});
    return;
  }
  feedScene(controls_, frame);
  sendCommands(controls_, frame);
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

} // namespace dwe::app::touch
