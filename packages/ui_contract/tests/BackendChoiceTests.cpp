#include <RecordingBackend.hpp>
#include <RmlUiBackend.hpp>
#include <RunningRecording.hpp>
#include <StandInBasePacks.hpp>
#include <Ui.hpp>
#include <UiBackendChoice.hpp>
#include <UiDesc.hpp>
#include <UiTableBackend.hpp>

#include <doctest/doctest.h>

#include <array>
#include <filesystem>
#include <string>
#include <vector>

#include "ContractDesc.hpp"

namespace dwe::contract {
namespace {

constexpr auto OldAbi = [](dwe_ui_backend_api& api) { api.info.abi = 0x00020000U; };
constexpr auto OtherContract = [](dwe_ui_backend_api& api) { api.info.contract_hash = 1U; };
constexpr auto OtherApi = [](dwe_ui_backend_api& api) {
  api.info.ui_api = {.minimum = {.major = 0, .minor = 1, .patch = 0},
                     .below = {.major = 0, .minor = 2, .patch = 0}};
};

constexpr std::array Linked{
    ui::LinkedBackend{.name = "recording", .entry = &dwe_ui_backend_entry_recording},
    ui::LinkedBackend{.name = "rmlui", .entry = &dwe_ui_backend_entry_rmlui},
    ui::LinkedBackend{.name = "old_abi", .entry = &ui_backend::changedRecording<OldAbi>},
    ui::LinkedBackend{.name = "other_contract",
                      .entry = &ui_backend::changedRecording<OtherContract>},
    ui::LinkedBackend{.name = "other_api", .entry = &ui_backend::changedRecording<OtherApi>}};

// The backend a wish makes, and the lines it warned.
struct Made {
  std::string backend;
  std::vector<std::string> lines;
};

Made madeFor(const ui::BackendWish& wish) {
  const test_support::StandInBasePacks packs{DWE_GAME_PACK};
  Made made;
  auto ui = ui::createUi(descOver(packs.files()),
                         ui::chooseBackend(Linked, wish, [&made](std::string_view line) {
                           made.lines.emplace_back(line);
                         }));
  REQUIRE_MESSAGE(ui.has_value(), ui.error().message);
  made.backend = ui::tableBackendName((*ui)->backend());
  return made;
}

ui::BackendWish wishFor(std::string backend) {
  return {.backend = std::move(backend), .folder = {}, .plugins = false};
}

} // namespace

TEST_CASE("a UI pack gets the linked backend it names, and the first one without a name") {
  CHECK(madeFor(wishFor("")).backend == "recording");
  const Made rmlui = madeFor(wishFor("rmlui"));
  CAPTURE(rmlui.lines);
  CHECK(rmlui.backend == "rmlui");
  CHECK(rmlui.lines.empty());
}

TEST_CASE("a backend of another ABI, contract or UI API runs the default with one line") {
  for (const auto& [name, why] :
       {std::pair{"old_abi", "ABI"}, std::pair{"other_contract", "contract"},
        std::pair{"other_api", "UI API"}, std::pair{"none_such", "no backend"}}) {
    CAPTURE(name);
    const Made made = madeFor(wishFor(name));
    CHECK(made.backend == "recording");
    REQUIRE(made.lines.size() == 1);
    CHECK(made.lines.front().find(name) != std::string::npos);
    CHECK(made.lines.front().find(why) != std::string::npos);
  }
}

TEST_CASE("a library a UI pack names is refused when missing, outside its folder or not allowed") {
  const std::filesystem::path folder{DWE_TEST_BACKEND_PLUGIN_DIR};
  for (const auto& [wish, why] :
       {std::pair{ui::BackendWish{.backend = "missing.so", .folder = folder, .plugins = true},
                  "missing"},
        std::pair{ui::BackendWish{.backend = "../x.so", .folder = folder, .plugins = true},
                  "inside"},
        std::pair{ui::BackendWish{.backend = "x.so", .folder = {}, .plugins = true},
                  "not in a folder"},
        std::pair{ui::BackendWish{.backend = "x.so", .folder = folder, .plugins = false},
                  "DWE_UI_PLUGINS"}}) {
    CAPTURE(wish.backend);
    const Made made = madeFor(wish);
    CHECK(made.backend == "recording");
    REQUIRE(made.lines.size() == 1);
    CHECK(made.lines.front().find(why) != std::string::npos);
  }
}

#if !defined(_WIN32)
TEST_CASE("a backend library a UI pack names runs, and one built for another contract does not") {
  const std::filesystem::path folder{DWE_TEST_BACKEND_PLUGIN_DIR};
  const auto plugin = ui::openBackendPlugin(folder / DWE_TEST_BACKEND_PLUGIN);
  REQUIRE_MESSAGE(plugin.has_value(), plugin.error().message);
  CHECK(plugin->entry != nullptr);

  const Made made =
      madeFor({.backend = DWE_TEST_BACKEND_PLUGIN, .folder = folder, .plugins = true});
  CHECK(made.backend == "test_plugin");
  CHECK(made.lines.empty());

  const Made refused =
      madeFor({.backend = DWE_TEST_OTHER_CONTRACT_PLUGIN, .folder = folder, .plugins = true});
  CHECK(refused.backend == "recording");
  REQUIRE(refused.lines.size() == 1);
  CHECK(refused.lines.front().find("contract") != std::string::npos);
}
#endif

} // namespace dwe::contract
