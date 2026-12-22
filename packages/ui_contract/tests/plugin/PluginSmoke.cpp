// Opens a backend's shared library the way the game does, sends a setting through it and waits for
// the command it answers: `dwe_ui_plugin_smoke [library]`, by default the recording backend next to
// the program. Needs no window, no content and no test framework, so it runs on any machine.
#include <FileSystem.hpp>
#include <Ui.hpp>
#include <UiBackendChoice.hpp>
#include <UiCommand.hpp>
#include <UiTableBackend.hpp>
#include <VirtualFileSystem.hpp>

#include <array>
#include <cstddef>
#include <cstdio>
#include <filesystem>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "../ContractDesc.hpp"

namespace dwe::contract {
namespace {

constexpr std::string_view Speaker = "carrier";

int fail(std::string_view what) {
  std::println(stderr, "plugin smoke: {}", what);
  return 1;
}

int run(const std::filesystem::path& library) {
  assets::MemoryFileSystem memory;
  memory.addFile("pack/pack.yaml", std::string_view{"id: base\nversion: 0.1.0\nlayer: base\n"});
  memory.addFile("pack/localization/en/smoke.yaml", std::string_view{"smoke.title: Smoke\n"});
  const std::array packs{assets::PackLocation{.fileSystem = &memory,
                                              .root = "pack",
                                              .fillsGaps = false,
                                              .origin = assets::PackOrigin::Engine}};
  const auto files = assets::VirtualFileSystem::mount(packs);
  if (!files) {
    return fail(files.error().message);
  }
  auto plugin = ui::openBackendPlugin(library);
  if (!plugin) {
    return fail(plugin.error().message);
  }
  auto made =
      ui::createUi(descOver(*files), ui::tableBackend(plugin->entry, std::move(plugin->library)));
  if (!made) {
    return fail(made.error().message);
  }
  ui::Ui& ui = **made;
  std::println("opened {}: {}", library.filename().string(), ui::tableBackendName(ui.backend()));

  ui.setSetting("bird.speaker", std::string{Speaker});
  ui.update();
  if (!ui.callScript("bird_action", "echo", std::vector<std::string>{"bird.speaker"})) {
    return fail("the backend refused the script");
  }
  ui.update();
  const std::vector<ui::UiCommand> commands = ui.takeCommands();
  if (commands.size() != 1 || commands.front().name != "bird_action" ||
      commands.front().value != ui::UiValue{std::string{Speaker}}) {
    return fail("the command did not come back with the setting's value");
  }
  std::println("ok: a setting went in and its command came back");
  return 0;
}

} // namespace
} // namespace dwe::contract

int main(int argc, char** argv) {
  const std::span arguments{argv, static_cast<std::size_t>(argc)};
  const std::filesystem::path library =
      arguments.size() > 1
          ? std::filesystem::path{arguments[1]}
          : std::filesystem::path{arguments[0]}.parent_path() / DWE_PLUGIN_SMOKE_LIBRARY;
  return dwe::contract::run(library);
}
