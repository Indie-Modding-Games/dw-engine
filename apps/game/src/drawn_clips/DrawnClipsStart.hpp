#pragma once

#include <AssetsPak.hpp>
#include <Platform.hpp>
#include <PlatformWindow.hpp>
#include <RhiDevice.hpp>

#include <expected>
#include <filesystem>
#include <memory>

namespace dwe::app {

struct Options;

using DrawnClips = std::shared_ptr<const assets::PakFileSystem>;

// What the start shows its progress on.
struct DrawnClipsStart {
  platform::Platform& platform;
  platform::Window& window;
  rhi::Device& device;
  const Options& options;
};

// The archive of the clips smooth motion draws the base pack's species with (dw-extractor:
// polish), kept at `archive`. The first start on a base pack, or on another version of the pass,
// makes it behind a progress bar. Without it, whatever the reason, the game draws the pack's own
// clips: only quitting meanwhile ends the run, with the exit code it gives.
std::expected<DrawnClips, int> openDrawnClips(const DrawnClipsStart& start,
                                              const std::filesystem::path& archive);

} // namespace dwe::app
