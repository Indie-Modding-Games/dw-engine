#pragma once

#include <dwe/debug/debug_ui.hpp>
#include <dwe/script/script_vm.hpp>

#include <optional>

namespace dwe::app {

class PlaySession;

// The field map's debug overlay (map_debug_overlay.hpp): F3 (debug_map_overlay), the console's
// map_overlay("on"|"off"|"toggle") and the control channel's overlay turn it on and off.
class MapOverlay {
public:
  void bind(script::ScriptVm& scripts);
  // Turns it on, off or over (nullopt); returns whether it is on.
  bool show(std::optional<bool> on);
  [[nodiscard]] bool shown() const { return shown_; }
  // The shapes of this frame, over the game being played (if any, and no movie).
  void draw(const PlaySession* play, bool showingMovie, debug::DebugUi& debugUi);

private:
  bool shown_ = false;
  debug::OverlayShapes shapes_;
};

} // namespace dwe::app
