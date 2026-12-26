#include "net/CoopLink.hpp"

#include <CoreLog.hpp>

#include <charconv>
#include <utility>

#include "coop/battles/CoopBattleEvents.hpp"
#include "coop/battles/CoopBattlesGateway.hpp"
#include "coop/duels/CoopDuels.hpp"
#include "coop/lobby/CoopLobbyEvents.hpp"
#include "coop/lobby/CoopScreen.hpp"
#include "coop/trades/CoopTrades.hpp"
#include "coop/world/CoopSync.hpp"
#include "dev_tools.hpp"
#include "online/OnlineFeature.hpp"
#include "play/session/PlaySession.hpp"

namespace dwe::app {

namespace {

constexpr double CoopShutdownSeconds = 1.5;

// The console's coop_fell("<player>"): the player 0 to 3, or nothing.
std::optional<game::coop::PlayerId> fellPlayer(std::string_view value) {
  int player = -1;
  const auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), player);
  if (error != std::errc{} || end != value.data() + value.size() || player < 0 ||
      std::cmp_greater_equal(player, game::coop::MaxPlayers)) {
    core::logWarning("coop fell: \"{}\" names no player (0 to 3)", value);
    return std::nullopt;
  }
  return static_cast<game::coop::PlayerId>(player);
}

// The co-op game's sync diagnostics (#359), developer tools like the console itself (F1),
// refused where the developer tools are off.
void bindConsole(script::ScriptVm& scripts, CoopContext& ctx, bool tuning) {
  const auto toolsOn = [&ctx, tuning](std::string_view tool) {
    if (!ctx.config.settings.app.devTools.value_or(DevToolsDefault) && !tuning) {
      core::logWarning("{}: the developer tools are off", tool);
      return false;
    }
    return true;
  };
  scripts.bindCommand(CoopSyncCommand, [&ctx, toolsOn](std::string_view value) {
    if (toolsOn("coop sync")) {
      ctx.sync.ask(value);
    }
  });
  scripts.bindCommand(CoopFellCommand, [&ctx, toolsOn](std::string_view value) {
    if (!toolsOn("coop fell")) {
      return;
    }
    if (const auto player = fellPlayer(value)) {
      ctx.state.fell = player;
    }
  });
}

} // namespace

std::unique_ptr<CoopLink> CoopLink::create(Deps deps) {
  PlayFlow& flow = deps.flow;
  auto feature = CoopFeature::create({.files = deps.files,
                                      .options = deps.options,
                                      .ui = deps.ui,
                                      .zoneOf = [&flow](std::string_view mapId) {
                                        const PlaySession* play = flow.playing();
                                        return play != nullptr
                                                   ? play->scene().queries().nameKeyOf(mapId)
                                                   : std::string{};
                                      }});
  auto online = OnlineFeature::create({.files = deps.files,
                                       .options = deps.options,
                                       .settings = deps.config.settings,
                                       .lobby = feature->lobby()});
  auto link = std::unique_ptr<CoopLink>{new CoopLink{deps, std::move(feature), std::move(online)}};
  bindConsole(deps.scripts, *link->ctx_, deps.options.tuning);
  link->rooms_.applyProfile();
  link->rooms_.restoreSettings();
  deps.flow.setBeforeEnd(
      [context = link->ctx_.get()](PlaySession& play) { bringGuestHome(*context, play, true); });
  return link;
}

CoopLink::CoopLink(const Deps& deps, std::unique_ptr<CoopFeature> feature,
                   std::unique_ptr<OnlineFeature> online)
    : feature_{std::move(feature)}, online_{std::move(online)},
      ctx_{std::make_unique<CoopContext>(CoopContext{.platform = deps.platform,
                                                     .files = deps.files,
                                                     .options = deps.options,
                                                     .config = deps.config,
                                                     .ui = deps.ui,
                                                     .flow = deps.flow,
                                                     .players = deps.players,
                                                     .lobby = feature_->lobby(),
                                                     .online = online_->rooms(),
                                                     .hud = feature_->hud(),
                                                     .whereabouts = feature_->whereabouts(),
                                                     .battles = feature_->battles(),
                                                     .leadBattles = feature_->leadBattles(),
                                                     .trades = feature_->trades(),
                                                     .duels = feature_->duels(),
                                                     .training = feature_->training(),
                                                     .events = feature_->events(),
                                                     .sync = feature_->sync(),
                                                     .bus = feature_->bus(),
                                                     .state = state_})},
      peerSync_{*ctx_}, playSync_{*ctx_}, present_{*ctx_}, rooms_{{.title = deps.title,
                                                                   .versus = deps.versus,
                                                                   .fade = deps.fade,
                                                                   .modes = deps.modes,
                                                                   .start = deps.start},
                                                                  *ctx_} {
  modules::EventBus& bus = feature_->bus();
  bus.subscribe<CoopBattleNoticed>(playSync_);
  bus.subscribe<CoopEnemiesRanHere>(playSync_);
  bus.subscribe<CoopHostStartAsked>(rooms_);
  bus.subscribe<CoopGuestProfileAsked>(rooms_);
  bus.subscribe<CoopOpenToJoinChanged>(rooms_);
  bus.subscribe<CoopRoamChanged>(rooms_);
  bus.subscribe<CoopHostWorldArrived>(rooms_);
}

CoopLink::~CoopLink() {
  feature_->bus().unsubscribe(playSync_);
  feature_->bus().unsubscribe(rooms_);
}

bool CoopLink::sharesWorld() const {
  const PlaySession* play = ctx_->flow.playing();
  return play != nullptr && play->coopGame() && ctx_->lobby.connection().connected();
}

void CoopLink::tick() {
  ctx_->lobby.tick(ctx_->platform.nowSeconds());
  if (const auto& ticket = ctx_->lobby.connection().player().seatTicket()) {
    if (std::string text = seatTicketText(*ticket); ctx_->config.settings.online.coopSeat != text) {
      ctx_->config.settings.online.coopSeat = std::move(text);
      ctx_->config.save();
    }
  }
  if (ctx_->flow.playing() == nullptr) {
    ctx_->online.tick(ctx_->platform.nowSeconds());
    ctx_->online.setSampleOffered(ctx_->options.onlineSample ||
                                  ctx_->config.settings.app.devTools.value_or(DevToolsDefault));
    screens::publish(ctx_->ui, ctx_->online.settings(), "online.revision");
    rooms_.remoteStart();
  }
  peerSync_.tick();
}

void CoopLink::shutDown() {
  if (PlaySession* play = ctx_->flow.playing()) {
    bringGuestHome(*ctx_, *play, true);
  }
  ctx_->lobby.shutDown([this] { return ctx_->platform.nowSeconds(); }, CoopShutdownSeconds);
}

CommandPort& CoopLink::watchedBattle() {
  return feature_->battles().guest();
}

} // namespace dwe::app
