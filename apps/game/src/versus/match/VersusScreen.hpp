#pragma once

#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/audio/audio.hpp>
#include <dwe/render/renderer.hpp>
#include <dwe/ui/ui.hpp>

#include <optional>
#include <string_view>
#include <utility>

#include "core/display/GraphicsOptions.hpp"
#include "field/FieldFeature.hpp"
#include "options.hpp"
#include "versus/match/VersusScreenState.hpp"

namespace dwe::app {

inline constexpr std::string_view VersusDocument = "versus";
// The main menu's entry that opens it.
inline constexpr std::string_view VersusCommand = "versus";
// Every action of the versus document goes to the game as this.
inline constexpr std::string_view VersusActionCommand = "versus_action";

// "Online versus" from the title screen: the versus flow (versus_flow.hpp) on the versus
// document, with the battles read from the command line's ruleset, the saves of the saves folder
// and WebRTC links (net::RtcPeerLink) through the signaling server of the game pack's
// versus/network.yaml or --versus-server. It never writes a save. Its battles show on the versus
// arena (versus_arena.hpp) with the document over them.
class VersusScreen {
public:
  // The renderer and the audio, which must outlive it, may be null: then the battles show only on
  // the document (and they are not timed by the fighters' models: see VersusArena::prepare).
  VersusScreen(const assets::VirtualFileSystem& files, const Options& options, bool keepsSaves,
               ui::Ui& ui, render::Renderer* renderer, audio::Audio* audio);
  ~VersusScreen();
  VersusScreen(const VersusScreen&) = delete;
  VersusScreen& operator=(const VersusScreen&) = delete;

  // Shows the versus menu; the rules are read the first time. False when they cannot be (the
  // log says why): the title stays.
  bool open();
  [[nodiscard]] bool active() const { return state_.active; }
  // Takes the document's commands while it is open; false for any other command.
  bool handle(const ui::UiCommand& command);
  [[nodiscard]] bool takesText() const {
    return state_.active && state_.flow && state_.flow->takesText();
  }
  // An online series this player won (true) or lost (false), once, for the online profile's
  // record; the local two-flow test gives none.
  std::optional<bool> takeOutcome() { return std::exchange(state_.outcome, std::nullopt); }
  void type(std::string_view text, bool enter);
  // The finisher's own button (the "extra" input; vs_combat.c: VS__tickInput's square).
  void pressFinisher();
  // Once per game tick: the network, the battle and the document's values.
  void tick(double nowSeconds);
  // Whether the player left the versus screens since the last call (the title shows again).
  [[nodiscard]] bool takeClosed();
  // The arena's scene while a battle shows on it, for the game to draw under the document; null
  // otherwise.
  [[nodiscard]] FieldFeature* arenaScene();
  // Once per drawn frame, before the arena is drawn: alpha between the last two ticks.
  void update(double frameSeconds, float alpha, const GraphicsOptions& graphics);
  // The smooth_motion setting (game::field::Field::setSmoothMotion) for the arena's drawing, now
  // and for an arena built later.
  void setSmoothMotion(bool on);
  // Connect the next links through the signaling server's relay (TURN) only (the online
  // profile's «relay only»).
  void setRelayOnly(bool on) { state_.relayOnly = on; }
  // The boosted techniques option (boosted_techniques) for the series this player hosts.
  void setBoostedMoves(bool on) { state_.boostedMoves = on; }
  // Drops the battles and the arena's models now, for a teardown that ends the renderer before
  // this screen (an autotest's); the screen shows nothing more.
  void shutDown();

private:
  VersusScreenState state_;
};

} // namespace dwe::app
