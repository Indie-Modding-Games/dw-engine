#pragma once

#include <UiTextFont.hpp>

#include <optional>
#include <string>

namespace dwe::app {

// The window, the renderer and the look of the texts and the UI.
struct LookOptions {
  int width = 1280;
  int height = 720;
  bool fullscreen = false;
  bool vsync = true;
  // The font of "original look" text (--text-font modern|original), instead of the packs' default;
  // for autotests.
  std::optional<ui::TextFont> textFont;
  // The skin of the UI (--ui-skin <id>), instead of the saved or the packs' default; for autotests.
  std::optional<std::string> uiSkin;
  // Starts with the default UI and no UI addon (--safe-ui, or Shift held as the game starts), for a
  // player whose addon breaks the game's screens.
  bool safeUi = false;
  // The field's enhanced graphics on top of the saved ones (--graphics shadows=off|round|sun,
  // lighting=on|off,colors=on|off; graphics_options.hpp): for captures and autotests, unsaved.
  std::optional<std::string> graphics;
  // Set by --compatible: a Vulkan 1.2 GPU that offers dynamic rendering and synchronization2
  // through their extensions is accepted instead of requiring Vulkan 1.3 core (the launcher's
  // compatibility mode; rhi/renderer_requirements.hpp). Off by default.
  bool compatibleMode = false;
  // Set by --vulkan13: stays on the Vulkan 1.3 path when the driver offers 1.4 (debugging).
  bool forceVulkan13 = false;
  // Set by --low-performance: starts the run with the potato preset (every heavy graphics option
  // off, graphics_options.hpp). The launcher's low-performance mode. Off by default.
  bool lowPerformance = false;
  std::string softwareMode = "auto";
  // Runs as a phone with this many MiB of memory (--phone-memory <MiB>, DeviceMemory.hpp): to
  // see on a computer what one does with the maps. 0, off.
  int phoneMemory = 0;
  // The language of the texts (--lang en|es...), instead of the saved one or the system's; for
  // autotests.
  std::optional<std::string> language;
};

} // namespace dwe::app
