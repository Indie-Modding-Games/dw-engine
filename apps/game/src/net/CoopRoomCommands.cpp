#include "net/CoopRoomCommands.hpp"

#include <dwe/screens/screen_settings.hpp>

#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

#include "coop/lobby/CoopScreen.hpp"
#include "flow/title/TitleDocuments.hpp"
#include "routes/RouteRun.hpp"

namespace dwe::app {

void CoopRoomCommands::run(contract::CommandId id, const ui::UiValue& value) {
  if (online(id, value)) {
    afterOnline(false);
    return;
  }
  // The title menu's co-op room actions belong to CoopScreen, before the generic UI add-ons and
  // option handlers, so they are neither consumed nor reported as unknown.
  CoopLobbyCommands lobby = deps_.context.lobby.commands();
  if (routing::consumed(routeCommand(lobby, id, value))) {
    startIfAsked();
  }
}

void CoopRoomCommands::closeOnline(const ui::UiValue& value) {
  if (online(contract::CommandId::OnlineClose, value)) {
    afterOnline(true);
  }
}

bool CoopRoomCommands::online(contract::CommandId id, const ui::UiValue& value) {
  CoopContext& ctx = deps_.context;
  const std::string* text = std::get_if<std::string>(&value);
  return ctx.online.handle(contract::commandName(id), text != nullptr ? *text : std::string{},
                           std::holds_alternative<bool>(value) && std::get<bool>(value),
                           ctx.platform.nowSeconds());
}

void CoopRoomCommands::startIfAsked() {
  deps_.context.bus.drain();
  if (std::exchange(continueAsked_, false)) {
    deps_.title.continueGame();
  }
}

void CoopRoomCommands::afterOnline(bool closing) {
  CoopContext& ctx = deps_.context;
  ctx.bus.drain();
  if (std::exchange(continueAsked_, false)) {
    ctx.ui.hide(OnlineRoomDocument);
    deps_.title.continueGame();
  }
  if (closing && ctx.flow.playing() == nullptr) {
    for (const std::string_view document : OnlineDocuments) {
      ctx.ui.hide(document);
    }
    deps_.title.show();
  }
  deps_.keepProfile();
  screens::publish(ctx.ui, ctx.online.settings(), "online.revision");
}

// coop_open_to_join is the pause menu's option too: the room's change is saved as the option's.
void CoopRoomCommands::onEvent(const CoopOpenToJoinChanged& changed) {
  CoopContext& ctx = deps_.context;
  ctx.config.settings.online.coopOpenToJoin = changed.open;
  ctx.config.save();
  ctx.ui.setSetting(CoopOpenToJoinSetting, changed.open);
}

void CoopRoomCommands::onEvent(const CoopRoamChanged& changed) {
  CoopContext& ctx = deps_.context;
  ctx.config.settings.online.coopRoam = std::string{coopRoamName(changed.roam)};
  ctx.config.save();
  ctx.ui.setSetting(CoopRoamSetting, *ctx.config.settings.online.coopRoam);
}

} // namespace dwe::app
