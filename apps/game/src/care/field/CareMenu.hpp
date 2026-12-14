#pragma once

#include <string_view>

namespace dwe::app {

// The care menu (an engine improvement, apps/docs/guides/quality-of-life.md): the partner's needs
// now, the most urgent first (screens::CareMenuView), over the field. `care` (C, the pad's D-pad
// up) opens it where the island map could open; cancel or the menu key close it.
inline constexpr std::string_view CareMenuDocument = "care_menu";
// The user setting that lets the key open it and shows the HUD's badge (care_menu, on by default).
inline constexpr std::string_view CareMenuSetting = "care_menu";
inline constexpr std::string_view CareAction = "care";

struct CareMenuKeys {
  bool canOpen = false;
  bool enabled = true;
  bool playing = false;
};

[[nodiscard]] constexpr bool careMenuOpens(const CareMenuKeys& keys) {
  return keys.canOpen && keys.enabled && keys.playing;
}

} // namespace dwe::app
