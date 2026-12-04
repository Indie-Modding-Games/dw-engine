#pragma once

#include <CommandRouter.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/core/error.hpp>

#include <memory>

#include "core/settings/UserSettings.hpp"
#include "options.hpp"
#include "core/settings/UserSettings.hpp"

namespace dwe::app {

class CoopScreen;
class OnlineRooms;

// What the online rooms need; they must outlive the feature. The co-op lobby is the rooms' backend
// (a room is a co-op game); settings give this player's profile and whether the sample rooms are
// offered (developer tools).
struct OnlineDeps {
  const assets::VirtualFileSystem& files;
  const Options& options;
  const UserSettings& settings;
  CoopScreen& lobby;
};

// The online screens (plan D1): the signaling server's public list, the room's lobby over the
// co-op connection and the online profile. The UI's online_* commands reach them through addRoutes.
class OnlineFeature {
public:
  [[nodiscard]] static std::unique_ptr<OnlineFeature> create(const OnlineDeps& deps);
  ~OnlineFeature();
  OnlineFeature(const OnlineFeature&) = delete;
  OnlineFeature& operator=(const OnlineFeature&) = delete;
  OnlineFeature(OnlineFeature&&) = delete;
  OnlineFeature& operator=(OnlineFeature&&) = delete;

  core::Result<void> addRoutes(routing::CommandRouter& router);
  [[nodiscard]] OnlineRooms& rooms() { return *rooms_; }

private:
  explicit OnlineFeature(std::unique_ptr<OnlineRooms> rooms);

  std::unique_ptr<OnlineRooms> rooms_;
};

} // namespace dwe::app
