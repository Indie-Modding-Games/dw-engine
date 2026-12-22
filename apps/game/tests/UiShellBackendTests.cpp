#include <ActionMap.hpp>
#include <Audio.hpp>
#include <AudioOutput.hpp>
#include <ContentUserUiAddons.hpp>
#include <InputState.hpp>
#include <LoadReport.hpp>
#include <Platform.hpp>
#include <RunningRecording.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "GamePackUi.hpp"
#include "core/settings/UserConfig.hpp"
#include "core/skins/UiAddonSetting.hpp"
#include "core/ui/UiShell.hpp"
#include "options.hpp"

namespace dwe::app {
namespace {

using ui_backend::RecordingBackend;
using ui_backend::StepKind;

platform::Platform windowlessPlatform() {
#if defined(_WIN32)
  _putenv_s("SDL_VIDEO_DRIVER", "dummy");
#else
  setenv("SDL_VIDEO_DRIVER", "dummy", 1);
#endif
  auto platform = platform::Platform::create();
  REQUIRE_MESSAGE(platform.has_value(), platform.error().message);
  return std::move(*platform);
}

// The game's own shell without a window over the packs, on a backend that draws its own screens:
// no classic UI's pack is there, so nothing it starts may ask for a document.
class ShellOverRecording {
public:
  explicit ShellOverRecording(std::string_view addonYaml = {}) {
    test_support::copyFolderToMemory(memory_, DWE_GAME_PACK, "packs/game");
    memory_.addFile("packs/base/pack.yaml", "id: base\nversion: 0.1.0\nlayer: base\npriority: 0\n");
    if (addonYaml.empty()) {
      files_ = test::mountPacks(memory_, {"packs/base", "packs/game"});
    } else {
      memory_.addFile("packs/shown/pack.yaml",
                      "id: shown\nversion: 0.1.0\nlayer: mods\npriority: 5\n");
      memory_.addFile("packs/shown/ui/addons/shown/addon.yaml", addonYaml);
      files_ = test::mountPacks(memory_, {"packs/base", "packs/game", "packs/shown"});
      config_.settings.ui.uiAddon = "shown";
    }
    texts_ = test::loadTexts(*files_, "en");
  }

  [[nodiscard]] UiShell::Start start() {
    return {.platform = platform_,
            .stage = {.size = {.width = 1280, .height = 720},
                      .files = *files_,
                      .texts = *texts_,
                      .display = display_,
                      .leftOutUiAddons = {},
                      .loadReport = report_},
            .options = options_,
            .config = config_,
            .sound = sound_,
            .backends = Linked};
  }

  Options& options() { return options_; }
  UiShell& shell() { return shell_; }
  modules::LoadReport& report() { return report_; }

private:
  static constexpr std::array Linked{
      ui::LinkedBackend{.name = "recording", .entry = &ui_backend::RunningRecording::entry<>}};

  assets::MemoryFileSystem memory_;
  std::unique_ptr<assets::VirtualFileSystem> files_;
  std::unique_ptr<localization::Catalog> texts_;
  platform::Platform platform_ = windowlessPlatform();
  audio::Audio sound_{std::make_unique<audio::NullOutput>()};
  Options options_;
  UserConfig config_;
  DisplayState display_;
  modules::LoadReport report_;
  UiShell shell_;
};

} // namespace

TEST_CASE("the game's UI starts, runs and closes on a backend that loads no documents") {
  ShellOverRecording run;
  run.options().devAssets = true;
  REQUIRE(run.shell().create(run.start()));
  REQUIRE(run.shell().finish(run.start()));
  RecordingBackend* backend = ui_backend::RunningRecording::get();
  REQUIRE(backend != nullptr);
  ui::Ui& ui = run.shell().ui();
  CHECK_FALSE(ui.takesDocuments());

  ui.show("pause_menu", true);
  const input::InputState input{input::defaultActionMap()};
  for (int frame = 0; frame < 3; ++frame) {
    ui.tick(input, 1.0 / 60.0);
    ui.update();
  }
  CHECK(backend->updates() == 3);
  CHECK(ui.isVisible("pause_menu"));
  CHECK(ui.hasModal());
  ui.hide("pause_menu");
  CHECK_FALSE(ui.hasModal());

  CHECK(backend->script("quit", "command", "").empty());
  ui.update();
  CHECK(ui.takeCommands().size() == 1);

  run.shell().close();
  CHECK(ui_backend::RunningRecording::get() == nullptr);
}

TEST_CASE("the UI pack that names the running backend is on without documents of its own") {
  ShellOverRecording run{"id: shown\nname: Shown\nversion: 1.0.0\nui_api: \"0.15\"\ntype: ui\n"
                         "backend: recording\n"};
  REQUIRE(run.shell().create(run.start()));
  CHECK(run.shell().ui().uiAddon() == "shown");
  CHECK(ui::UiValue{std::string{}} == run.shell().ui().setting(UiAddonProblemSetting));
}

} // namespace dwe::app
