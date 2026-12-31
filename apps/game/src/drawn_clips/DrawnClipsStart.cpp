#include "drawn_clips/DrawnClipsStart.hpp"

#include <CoreLog.hpp>
#include <DiscInstall.hpp>
#include <PolishPack.hpp>

#include <imgui.h>
#include <imgui_impl_sdl3.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <stop_token>
#include <string>
#include <thread>
#include <utility>
#include <variant>
#include <vector>

#include "drawn_clips/DrawnClipsTries.hpp"
#include "first_run/FirstRunLanguage.hpp"
#include "first_run/FirstRunPanel.hpp"
#include "first_run/first_run_constants.hpp"
#include "first_run/first_run_text_keys.hpp"
#include "first_run/imgui_session.hpp"
#include "options.hpp"

namespace dwe::app {

namespace {

// The pack made of the player's disc, as a folder or an archive.
struct BasePack {
  std::filesystem::path root;
  std::unique_ptr<const assets::FileSystem> files;
  std::string manifest;
};

core::Result<BasePack> openBasePack(const std::filesystem::path& content) {
  const std::filesystem::path archive = content / content::BasePackArchiveName;
  std::error_code error;
  if (std::filesystem::is_regular_file(archive, error)) {
    auto pack = assets::PakFileSystem::open(archive);
    if (!pack) {
      return std::unexpected{pack.error()};
    }
    auto manifest = polish::polishManifest(**pack);
    if (!manifest) {
      return std::unexpected{manifest.error()};
    }
    return BasePack{.root = archive, .files = std::move(*pack), .manifest = std::move(*manifest)};
  }
  BasePack base{.root = content / content::BasePackFolderName,
                .files = std::make_unique<assets::DiskFileSystem>(),
                .manifest = {}};
  auto manifest = polish::polishManifest(*base.files, base.root);
  if (!manifest) {
    return std::unexpected{manifest.error()};
  }
  base.manifest = std::move(*manifest);
  return base;
}

// Files that stop reading when asked to, so that a run that ends does not wait for the whole pack.
class StoppableFiles final : public assets::FileSystem {
public:
  StoppableFiles(const assets::FileSystem& files, std::stop_token stop)
      : files_{files}, stop_{std::move(stop)} {}

  [[nodiscard]] core::Result<std::vector<std::string>>
  listFiles(const std::filesystem::path& folder) const override {
    return files_.listFiles(folder);
  }
  [[nodiscard]] core::Result<std::vector<std::byte>>
  readFile(const std::filesystem::path& file) const override {
    return stop_.stop_requested() ? core::fail("stopped") : files_.readFile(file);
  }
  [[nodiscard]] core::Result<std::uint64_t>
  fileSize(const std::filesystem::path& file) const override {
    return files_.fileSize(file);
  }

private:
  const assets::FileSystem& files_;
  std::stop_token stop_;
};

// The pack being written on its own thread.
class PackWriter {
public:
  PackWriter(const BasePack& base, const std::filesystem::path& archive)
      : thread_{[this, &base, archive](const std::stop_token& stop) {
          write(StoppableFiles{*base.files, stop}, base, archive);
          done_ = true;
        }} {}

  [[nodiscard]] bool done() const { return done_; }
  [[nodiscard]] float share() const { return share_; }
  void wait() { thread_.join(); }

private:
  void write(const StoppableFiles& files, const BasePack& base,
             const std::filesystem::path& archive) {
    const auto started = std::chrono::steady_clock::now();
    const auto written = polish::writePolishPack(
        files, base.root, base.manifest, archive, [this](std::size_t species, std::size_t total) {
          share_ =
              static_cast<float>(species) / static_cast<float>(std::max<std::size_t>(total, 1));
        });
    if (!written) {
      core::logWarning("game: the species keep their own clips: {}", written.error().message);
      return;
    }
    const std::chrono::duration<double> seconds = std::chrono::steady_clock::now() - started;
    core::logInfo("game: the drawn clips of {} species are ready in {:.1f} s", *written,
                  seconds.count());
  }

  std::atomic<float> share_ = 0.0F;
  std::atomic_bool done_ = false;
  std::jthread thread_;
};

bool quitAsked(platform::Platform& platform) {
  std::vector<platform::Event> events;
  platform.pollEvents(events, [](const SDL_Event& raw) { ImGui_ImplSDL3_ProcessEvent(&raw); });
  return std::ranges::any_of(events, [](const platform::Event& event) {
    return std::holds_alternative<platform::QuitRequested>(event);
  });
}

void drawProgress(const std::string& line, float share) {
  first_run::beginFrame();
  first_run::beginPanel();
  ImGui::SetCursorPosY((ImGui::GetWindowHeight() * first_run::PanelCentre) -
                       ImGui::GetFrameHeightWithSpacing());
  first_run::textWrapped(line);
  ImGui::ProgressBar(share, {first_run::FillWidth, first_run::AutoHeight});
  ImGui::End();
}

// Shows how far the writer is until it ends; false when the player quits meanwhile.
bool watch(PackWriter& writer, const DrawnClipsStart& start) {
  const first_run::FirstRunLanguage language{start.options.language};
  const auto session =
      first_run::ImGuiSession::create(start.window, start.device, language.texts().language());
  if (!session) {
    core::logWarning("game: {}", session.error().message);
    writer.wait();
    return true;
  }
  const std::string line = language.texts()(first_run::keys::DrawnClips);
  while (!writer.done()) {
    if (quitAsked(start.platform)) {
      return false;
    }
    drawProgress(line, writer.share());
    first_run::present(start.platform, start.device);
  }
  return true;
}

// False when the player quits meanwhile.
bool makeArchive(const BasePack& base, const DrawnClipsStart& start,
                 const std::filesystem::path& archive) {
  PackWriter writer{base, archive};
  return watch(writer, start);
}

} // namespace

std::expected<DrawnClips, int> openDrawnClips(const DrawnClipsStart& start,
                                              const std::filesystem::path& archive) {
  const auto base = openBasePack(start.options.content);
  if (!base) {
    core::logDebug("game: no base pack to smooth: {}", base.error().message);
    return nullptr;
  }
  if (!polish::isPolishCurrent(archive, base->manifest)) {
    const DrawnClipsTries tries{archive, base->manifest};
    if (tries.spent()) {
      core::logWarning(
          "game: the species keep their own clips: making others ended the game twice");
      return nullptr;
    }
    tries.begin();
    const bool stayed = makeArchive(*base, start, archive);
    tries.end();
    if (!stayed) {
      return std::unexpected{EXIT_SUCCESS};
    }
  }
  if (!polish::isPolishCurrent(archive, base->manifest)) {
    return nullptr;
  }
  auto pack = assets::PakFileSystem::open(archive);
  return pack ? DrawnClips{std::move(*pack)} : nullptr;
}

} // namespace dwe::app
