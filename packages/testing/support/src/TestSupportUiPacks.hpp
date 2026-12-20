#pragma once

#include <cstdlib>
#include <filesystem>
#include <string>
#include <string_view>

// The packs the tests that show screens read, for the test targets that link dwe_test_ui_packs.
// Each folder can come from the environment instead of the build, so a test program built from one
// checkout runs on another: the classic UI's CI runs dwe's screen tests on its own checkout
// (apps/docs/architecture/ui.md, "Where the UI lives").
namespace dwe::test_support {

inline constexpr std::string_view UiPacksVariable = "DWE_UI_PACKS";
inline constexpr std::string_view GamePackVariable = "DWE_GAME_PACK";
inline constexpr std::string_view ClassicUiPackName = "ui_classic";

namespace detail {

inline std::filesystem::path folderFrom(std::string_view variable, const char* built) {
  const char* value = std::getenv(std::string{variable}.c_str());
  return std::filesystem::path{value != nullptr && *value != '\0' ? value : built};
}

} // namespace detail

// The folder of the UI's packs: DWE_UI_PACKS from the environment, else the build's (the
// dw-ui-classic submodule).
inline std::filesystem::path uiPacksFolder() {
  return detail::folderFrom(UiPacksVariable, DWE_UI_PACKS);
}

// The classic UI's pack: its pack.yaml and its ui/ folder.
inline std::filesystem::path classicUiPack() {
  return uiPacksFolder() / ClassicUiPackName;
}

// The smallest UI the engine loads, kept in dwe for the tests of the engine itself: one screen and
// an addon.yaml with its ui_api.
inline std::filesystem::path uiTestPack() {
  return std::filesystem::path{DWE_UI_TEST_PACK};
}

#ifdef DWE_GAME_PACK
// The game pack: DWE_GAME_PACK from the environment, else the build's. The translation packs are
// its siblings.
inline std::filesystem::path gamePack() {
  return detail::folderFrom(GamePackVariable, DWE_GAME_PACK);
}
#endif

} // namespace dwe::test_support
