#pragma once

#include <ActionMap.hpp>
#include <ContentUserData.hpp>
#include <PlatformEvents.hpp>

#include <chrono>
#include <string_view>

namespace dwe::app {

// The logic runs at a fixed 60 ticks per second; rendering interpolates between ticks. The
// original's loop (main.c:3933, gameLoop: input, script, objects, drawing, then VSync(3)) runs 20
// times a second; the field counts its frames at that rate out of these ticks.
inline constexpr double TickSeconds = 1.0 / 60.0;
// One of the original's frames, 20 a second (main.c: gameLoop waits VSync(3)).
inline constexpr double OriginalFrameSeconds = 1.0 / 20.0;
// A longer frame (a stall, a breakpoint) runs at most this much logic, so the game slows down
// instead of spiralling.
inline constexpr double MaxFrameSeconds = 0.25;
// The pause menu, and the title screen's menu (R3.9).
inline constexpr std::string_view MenuDocument = "pause_menu";
inline constexpr std::string_view MainMenuDocument = "main_menu";
// The DS format's panel home (ui/digibuddy): the island map and the entries, shown when no menu is
// open.
inline constexpr std::string_view DigiBuddyDocument = "digibuddy";
// The page the pause menu opens on when the game shows it ("options" for the pad's Select,
// «Opciones en partida»); empty for its main page. Read by the menu's on_show.
inline constexpr std::string_view MenuStartPageSetting = "pause_menu.start_page";
// Where the game keeps the player's own files (settings, saves), shared with dwe-sim
// (content/user_data.hpp).
using content::UserDataApplication;
using content::UserDataOrganization;
// The exit code when the GPU stops responding (a lost device): the launcher shows the crash report.
inline constexpr int DeviceLostExitCode = 113;
// No GPU path made the device, 1.2 compatible included: the launcher retries on its next step.
inline constexpr int GraphicsStartExitCode = 114;

// How long to sleep per loop while there is nothing to draw, about one display refresh.
inline constexpr std::chrono::milliseconds IdleWait{16};

#ifdef NDEBUG
inline constexpr bool Validation = false;
#else
inline constexpr bool Validation = true;
#endif

// How a run's log names the validation layer: on, unavailable (requested but not installed) or off
// (not requested).
constexpr const char* validationState(bool enabled) {
  if (enabled) {
    return "on";
  }
  return Validation ? "unavailable" : "off";
}

// Players may drop an SDL mapping file next to the game to support controllers SDL does not know
// yet.
void loadUserGamepadMappings();

// Whether key is bound to opening and closing the console, so it must reach the game even while the
// console has the keyboard.
bool togglesConsole(const input::ActionMap& map, platform::KeyCode key);

// Frames per second over the last half second, for the debug overlay.
struct FpsCounter {
  double windowStart = 0.0;
  int frames = 0;
  double framesPerSecond = 0.0;

  void frame(double now);
};

} // namespace dwe::app
