#include <FileSystem.hpp>
#include <TestPackMount.hpp>
#include <TestSupportUiPacks.hpp>
#include <UiAddon.hpp>
#include <UiContractEntry.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <array>
#include <string>

namespace dwe::ui {
namespace {

TEST_CASE("the engine takes a UI from the pack folder it is given and checks its UI API") {
  const assets::DiskFileSystem disk;
  const auto files = test_support::mountTestPacks(
      std::array{test_support::enginePack(disk, test_support::uiTestPack())});
  const auto addon = readUiAddon(*files, DefaultUiFolder);
  REQUIRE_MESSAGE(addon.has_value(), test_support::errorMessage(addon));
  const auto compatible = checkUiApi(*addon);
  CHECK_MESSAGE(compatible.has_value(), test_support::errorMessage(compatible));
  REQUIRE(addon->screens.contains("probe"));
  CHECK(files->resolve(addon->screens.at("probe")) != nullptr);
}

TEST_CASE("a UI written for another UI API is refused, naming the engine's") {
  const auto addon = parseUiAddon("id: default\nname: Old\nversion: '1'\nui_api: '1.0'\ntype: ui\n"
                                  "screens:\n  probe: probe/document\n",
                                  DefaultUiFolder);
  REQUIRE_MESSAGE(addon.has_value(), test_support::errorMessage(addon));
  const auto refused = checkUiApi(*addon);
  REQUIRE_FALSE(refused.has_value());
  CHECK(refused.error().message.contains(uiApiVersionText(CurrentUiApiVersion)));
}

} // namespace
} // namespace dwe::ui
