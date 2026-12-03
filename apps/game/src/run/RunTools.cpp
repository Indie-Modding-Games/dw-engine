#include "run/RunTools.hpp"

#include <dwe/core/log.hpp>
#include <dwe/game/save/slots.hpp>

#include <chrono>
#include <format>
#include <system_error>
#include <utility>

namespace dwe::app {

void StagedSaves::replace(std::filesystem::path folder) {
  clear();
  folder_ = std::move(folder);
}

void StagedSaves::clear() {
  if (folder_) {
    std::error_code ignored;
    std::filesystem::remove_all(*folder_, ignored);
    folder_.reset();
  }
}

core::Result<std::filesystem::path> stageRouteSave(const std::filesystem::path& save) {
  const std::filesystem::path folder =
      std::filesystem::temp_directory_path() /
      std::format("dwe-route-save-{}", std::chrono::steady_clock::now().time_since_epoch().count());
  std::error_code error;
  std::filesystem::create_directories(folder, error);
  if (!error) {
    std::filesystem::copy_file(
        save, folder / game::save::slotFileName({.kind = game::save::SlotKind::Manual, .index = 1}),
        std::filesystem::copy_options::overwrite_existing, error);
  }
  if (error) {
    return core::fail(std::format("load_save {}: {}", save.string(), error.message()));
  }
  return folder;
}

core::Result<void> RunTools::open(Options& options) {
  if (options.autotest) {
    if (auto opened = openAutotest(options); !opened) {
      return core::fail(std::format("autotest: {}", opened.error().message));
    }
  }
  if (options.trace) {
    auto opened = StateTrace::open(*options.trace);
    if (!opened) {
      return core::fail(std::format("trace: {}", opened.error().message));
    }
    trace = std::move(*opened);
  }
  if (options.control) {
    controlLog = keepControlLog();
    auto opened = ControlSocket::open(*options.control);
    if (!opened) {
      return std::unexpected{opened.error()};
    }
    controlSocket = std::move(*opened);
  }
  return {};
}

core::Result<void> RunTools::openAutotest(Options& options) {
  auto loaded = Autotest::load(*options.autotest, options.shots, options.skipSteps);
  if (!loaded) {
    return std::unexpected{loaded.error()};
  }
  autotest = std::move(*loaded);
  // Like the opening's questions and the movies, the opening's chain is left out of an autotest:
  // its routes start on a free field, unless one says new_game: original (--new-game-chain still
  // wins).
  if (!options.newGameChain) {
    options.newGameChain = autotest->newGameChain().value_or(session::NewGameChain::Seeded);
  }
  if (const auto& save = autotest->loadSave()) {
    auto staged = stageRouteSave(*save);
    if (!staged) {
      return std::unexpected{staged.error()};
    }
    core::logInfo("autotest: loading {}", save->string());
    routeSaves.replace(*staged);
    options.saves = *staged;
    options.load = game::save::SlotId{.kind = game::save::SlotKind::Manual, .index = 1};
    options.newGame = false;
  }
  return {};
}

} // namespace dwe::app
