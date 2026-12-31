#pragma once

#include <AssetsPak.hpp>
#include <CommandRouter.hpp>
#include <CoreError.hpp>
#include <Ui.hpp>
#include <VirtualFileSystem.hpp>

#include <memory>

#include "options.hpp"

namespace dwe::audio {
class Audio;
} // namespace dwe::audio

namespace dwe::render {
class Renderer;
} // namespace dwe::render

namespace dwe::app {

class VersusScreen;

// What the online versus needs; they must outlive the feature. Without a renderer the arena is
// not drawn (tests); without audio it is silent.
struct VersusDeps {
  const assets::VirtualFileSystem& files;
  const Options& options;
  bool keepsSaves = true;
  ui::Ui& ui;
  render::Renderer* renderer = nullptr;
  audio::Audio* audio = nullptr;
  // The clips the arena draws the species with (FieldSceneDesc::drawnClips).
  std::shared_ptr<const assets::PakFileSystem> drawnClips = nullptr;
};

// The online versus from the title's menu (plan D1): its menu, rooms and arena. The UI's versus
// commands reach it through addRoutes.
class VersusFeature {
public:
  [[nodiscard]] static std::unique_ptr<VersusFeature> create(VersusDeps deps);
  ~VersusFeature();
  VersusFeature(const VersusFeature&) = delete;
  VersusFeature& operator=(const VersusFeature&) = delete;
  VersusFeature(VersusFeature&&) = delete;
  VersusFeature& operator=(VersusFeature&&) = delete;

  core::Result<void> addRoutes(routing::CommandRouter& router);
  [[nodiscard]] VersusScreen& screen() { return *screen_; }

private:
  explicit VersusFeature(const VersusDeps& deps);

  std::unique_ptr<VersusScreen> screen_;
};

} // namespace dwe::app
