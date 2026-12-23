#include "net/CoopRooms.hpp"

#include <CommandId.hpp>
#include <CoreLog.hpp>
#include <ScreenSettings.hpp>

#include <charconv>
#include <string>
#include <utility>

#include "coop/battles/CoopBattlesGateway.hpp"
#include "coop/duels/CoopDuels.hpp"
#include "coop/lobby/CoopScreen.hpp"
#include "coop/trades/CoopTrades.hpp"
#include "coop/world/CoopSync.hpp"
#include "dev_tools.hpp"
#include "net/CoopNames.hpp"
#include "online/OnlineFeature.hpp"
#include "play/session/PlaySession.hpp"
#include "routes/RouteRun.hpp"
#include "session_start.hpp"

namespace dwe::app {

namespace {

core::Result<game::save::SaveFile> readSaveSlot(const assets::VirtualFileSystem& files,
                                                const Options& options, game::save::SlotId slot,
                                                bool backup) {
  auto storage = saveStorageFor(options, true);
  if (!storage) {
    return core::fail("save storage is not available");
  }
  auto settings = game::save::loadSaveSettings(files);
  if (!settings) {
    return std::unexpected{settings.error()};
  }
  game::save::SaveSlots slots{*storage, *settings};
  return backup ? slots.loadBackup(slot) : slots.load(slot);
}

// The tamer of the save played last, for a player whose profile has no name (#499).
std::string recentTamer(const assets::VirtualFileSystem& files, const Options& options) {
  auto storage = saveStorageFor(options, true);
  auto settings = game::save::loadSaveSettings(files);
  if (!storage || !settings) {
    return {};
  }
  const std::vector<game::save::SlotInfo> listed =
      game::save::SaveSlots{*storage, *settings}.list();
  return newestTamer(listed);
}

// A room's command: one that may host or join, which is when the name goes out.
bool opensRoom(contract::CommandId id) {
  const std::string_view name = contract::commandName(id);
  return name.starts_with("coop_") || name.starts_with("online_");
}

} // namespace

void CoopRooms::restoreSettings() {
  if (ctx_->config.settings.online.coopSeat) {
    if (auto ticket = parseSeatTicket(*ctx_->config.settings.online.coopSeat)) {
      ctx_->lobby.connection().player().restoreSeatTicket(std::move(*ticket));
    }
  }
  ctx_->lobby.options().setCoopDifficulty(
      coopDifficultyOf(coopLevelOf(ctx_->config.settings.online.coopDifficulty)));
  ctx_->lobby.options().setOpenToJoin(ctx_->config.settings.online.coopOpenToJoin.value_or(true));
  ctx_->ui.setSetting(CoopOpenToJoinSetting,
                      ctx_->config.settings.online.coopOpenToJoin.value_or(true));
  const game::coop::CoopRoam savedRoam =
      coopRoamOf(ctx_->config.settings.online.coopRoam.value_or(std::string{}));
  ctx_->lobby.options().setCoopRoam(savedRoam);
  ctx_->ui.setSetting(CoopRoamSetting, std::string{coopRoamName(savedRoam)});
  if (ctx_->options.onlineSample) {
    ctx_->online.setSample(true, ctx_->platform.nowSeconds());
  }
}

void CoopRooms::applyProfile() {
  const OnlineProfile& profile = ctx_->online.profile();
  ctx_->lobby.connection().player().setPlayerName(coopPlayerName(
      {.profile = profile.name(),
       .profileNamed = profile.named(),
       .chosen = {},
       .recent = profile.named() ? std::string{} : recentTamer(ctx_->files, ctx_->options)}));
  ctx_->lobby.connection().player().setPlayerIcon(ctx_->online.profile().icon());
  ctx_->lobby.options().setRelayOnly(ctx_->online.profile().relayOnly());
  deps_.versus.setRelayOnly(ctx_->online.profile().relayOnly());
}

void CoopRooms::keepProfile() {
  if (!ctx_->online.takeProfileChanged()) {
    return;
  }
  ctx_->online.profile().store(ctx_->config.settings);
  ctx_->config.save();
  applyProfile();
}

void CoopRooms::remoteStart() {
  ctx_->bus.drain();
  auto networkSave = std::exchange(hostWorld_, std::nullopt);
  if (!networkSave) {
    return;
  }
  deps_.title.hide();
  PlayStart start{.load = std::nullopt,
                  .backup = false,
                  .saveTo = std::nullopt,
                  .choice = std::nullopt,
                  .withoutSaving = false,
                  .rulesetId = std::nullopt,
                  .modeId = std::nullopt,
                  .networkSaveText = std::move(*networkSave)};
  deps_.start(start);
  if (PlaySession* play = ctx_->flow.playing()) {
    followHost(*play);
  }
}

// A guest's game in the host's world: its own variant, the notice of what it keeps and its
// partner and bag on their way home.
void CoopRooms::followHost(PlaySession& play) {
  CoopScreen& lobby = ctx_->lobby;
  const bool otherVariant = lobby.guest().startedInOtherVariant();
  const game::modes::GameMode* ownMode = deps_.modes.find(lobby.guest().ownVariant());
  const game::modes::GameMode* hostMode = deps_.modes.find(lobby.guest().hostVariant());
  play.followOwnVariant(ownMode);
  play.followHostOptions(lobby.guest().hostOptions());
  const bool goesHome = !otherVariant || (ownMode != nullptr && hostMode != nullptr &&
                                          game::modes::takesProgressFrom(*ownMode, *hostMode));
  ctx_->state.fieldNotice =
      FieldNotice{.key = !otherVariant ? CoopGuestNotSavedText
                         : goesHome    ? CoopGuestOtherVariantText
                                       : CoopGuestOtherVariantKeptText,
                  .peer = coopPeerLabel(false, lobby.connection().seating().remoteName())};
  const auto home = lobby.guest().broughtHome();
  if (!goesHome || !home) {
    return;
  }
  if (auto begun = ctx_->state.guestHome.begin(*home, lobby.connection().seating().remoteName(),
                                               ctx_->platform.nowSeconds());
      !begun) {
    core::logWarning("coop: the partner and the bag will not go home: {}", begun.error().message);
  }
}

void CoopRooms::act(contract::CommandId id, const ui::UiValue& value) {
  if (!ctx_->online.profile().named() && opensRoom(id)) {
    applyProfile();
  }
  static_cast<void>(routeCommand(commands_, id, value));
}

std::optional<bool> CoopRooms::hostsStart(const PlayStart& start) {
  // The host's own save, picked for the room's start: that game is the co-op one.
  bool hostsCoop = false;
  if (ctx_->lobby.guest().selectingGuestProfile() || ctx_->lobby.host().selectingHostStart()) {
    if (!start.load) {
      ctx_->lobby.reportError("choose_saved_game");
      deps_.title.show();
      return std::nullopt;
    }
    auto save = readSaveSlot(ctx_->files, ctx_->options, *start.load, start.backup);
    if (!save) {
      ctx_->lobby.reportError(save.error().message);
      deps_.title.show();
      return std::nullopt;
    }
    auto saveText = game::save::writeSaveFile(*save);
    if (!saveText) {
      ctx_->lobby.reportError(saveText.error().message);
      deps_.title.show();
      return std::nullopt;
    }
    if (ctx_->lobby.guest().selectingGuestProfile()) {
      if (auto provided =
              ctx_->lobby.guest().provideGuestSave(*saveText, *start.load, start.backup);
          !provided) {
        ctx_->lobby.reportError(provided.error().message);
        deps_.title.show();
      }
      return std::nullopt;
    }
    if (auto sent = ctx_->lobby.host().sendHostStart(*saveText); !sent) {
      ctx_->lobby.reportError(sent.error().message);
      deps_.title.show();
      return std::nullopt;
    }
    hostsCoop = true;
  }
  return hostsCoop;
}

void CoopRooms::leaveIfHostLeft() {
  if (!std::exchange(ctx_->state.hostLeft, false) || ctx_->flow.playing() == nullptr) {
    return;
  }
  // The guest's game was the host's world: with the room gone it ends, and the main menu says
  // why (coop_hud.hpp). A link that only dropped (the host did not end the game) goes back to
  // the room at once: its seat waits for it (#356).
  const std::string droppedFrom = ctx_->lobby.guest().droppedFrom();
  core::logInfo("coop: {}", droppedFrom.empty()
                                ? "the host closed the room, back to the title screen"
                                : "the link to the host dropped, back to the room");
  ctx_->lobby.leave();
  ctx_->flow.toTitle();
  deps_.fade.setDarkness(0.0F);
  deps_.fade.setWhiteness(0.0F);
  deps_.title.show();
  if (droppedFrom.empty()) {
    ctx_->hud.notice(CoopHostLeftText);
  } else {
    ctx_->hud.notice(CoopRejoiningText);
    deps_.title.hide();
    ctx_->online.rejoin(droppedFrom, ctx_->platform.nowSeconds());
    ctx_->ui.show(OnlineRoomsDocument, true);
    screens::publish(ctx_->ui, ctx_->online.settings(), "online.revision");
  }
}

bool CoopRooms::takesText() const {
  return ctx_->lobby.takesText() || ctx_->online.takesText();
}

void CoopRooms::type(std::string_view text, bool enter) {
  if (ctx_->lobby.takesText()) {
    ctx_->lobby.type(text, enter);
  } else if (ctx_->online.takesText()) {
    ctx_->online.type(text, enter, ctx_->platform.nowSeconds());
    keepProfile();
  }
}

void CoopRooms::gameStarted(const PlayStart& start, PlaySession& play) {
  ctx_->state.fieldNotice.reset();
  if (start.coopGuest()) {
    return;
  }
  if (const auto note = play.takeCoopReturnNote()) {
    ctx_->state.fieldNotice =
        FieldNotice{.key = CoopCameHomeText, .peer = coopPeerLabel(false, note->host)};
  }
}

} // namespace dwe::app
