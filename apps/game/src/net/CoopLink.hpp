#pragma once

#include <dwe/game/modes/mode_catalog.hpp>
#include <dwe/render/screen_fade.hpp>
#include <dwe/script/script_vm.hpp>

#include <functional>
#include <memory>

#include "coop/CoopFeature.hpp"
#include "net/CoopContext.hpp"
#include "net/CoopPeerSync.hpp"
#include "net/CoopPlaySync.hpp"
#include "net/CoopPresent.hpp"
#include "net/CoopRooms.hpp"

namespace dwe::app {

class OnlineFeature;

// The co-op game and the online rooms as the run plays them (multiplayer.md): the lobby and the
// rooms, the gameplay bridges to the others, what is shared around each tick and what the frame
// draws of the others.
class CoopLink {
public:
  struct Deps {
    const platform::Platform& platform;
    const assets::VirtualFileSystem& files;
    const Options& options;
    UserConfig& config;
    ui::Ui& ui;
    PlayFlow& flow;
    PlayerRegistry& players;
    script::ScriptVm& scripts;
    TitleScreen& title;
    VersusScreen& versus;
    render::ScreenFade& fade;
    const game::modes::ModeCatalog& modes;
    std::function<void(const PlayStart&)> start;
  };

  [[nodiscard]] static std::unique_ptr<CoopLink> create(Deps deps);
  ~CoopLink();

  [[nodiscard]] CoopScreen& lobby() { return ctx_->lobby; }
  [[nodiscard]] OnlineRooms& online() { return ctx_->online; }
  [[nodiscard]] CoopRooms& rooms() { return rooms_; }
  [[nodiscard]] CoopPlaySync& playSync() { return playSync_; }
  [[nodiscard]] CoopPresent& present() { return present_; }
  // The battle this player follows on its HUD, which takes the battle document's commands.
  [[nodiscard]] CommandPort& watchedBattle();
  // Co-op: menus and pause hold only this player's input; the world goes on (shared_pause.hpp).
  [[nodiscard]] bool sharesWorld() const;
  // The lobby's and the rooms' tick, the room's start of a game and the bridges.
  void tick();
  // Leaves the room at once: the others do not wait on the transport's keep-alive.
  void shutDown();

private:
  CoopLink(const Deps& deps, std::unique_ptr<CoopFeature> feature,
           std::unique_ptr<OnlineFeature> online);

  std::unique_ptr<CoopFeature> feature_;
  std::unique_ptr<OnlineFeature> online_;
  CoopState state_;
  std::unique_ptr<CoopContext> ctx_;
  CoopPeerSync peerSync_;
  CoopPlaySync playSync_;
  CoopPresent present_;
  CoopRooms rooms_;
};

} // namespace dwe::app
