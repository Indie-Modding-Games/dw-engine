#pragma once

#include <dwe/core/error.hpp>
#include <dwe/core/math.hpp>
#include <dwe/input/action_map.hpp>
#include <dwe/platform/events.hpp>
#include <dwe/render/drawer.hpp>
#include <dwe/render/quad_batch.hpp>
#include <dwe/render/renderer.hpp>

#include <SDL3/SDL_events.h>

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "ds_layout.hpp"

namespace dwe::app {

// What a phone or a tablet shows on its screen, as a gamepad of its own: a floating stick under the
// left thumb (it appears where the finger lands on the left half; a short push walks, a push to the
// stop runs) and a few round buttons on the right. The fingers on them become
// platform::GamepadAxisMoved and GamepadButtonChanged events of one virtual gamepad (PadId), so the
// game reads them like any other gamepad; a finger anywhere else is left to the pointer. What the
// big button does now, which its icon says: the hand (nothing near: the care of the partner), a
// speech bubble (a Digimon to talk to), a check (a sign or an object to read or take, a menu to
// accept) and the fishing rod.
enum class TouchAction : std::uint8_t { Praise, Talk, Accept, Fish };

class TouchControls {
public:
  // The id of the virtual gamepad; connected() announces it.
  static constexpr platform::GamepadId PadId = 0xFFFFFF00U;

  struct Control {
    platform::GamepadButton button;
    glm::vec2 position;
    glm::vec2 size;
    glm::vec4 tint;
    // A control that sends a game command (UiCommand) when it is pressed, instead of a gamepad
    // button.
    std::string command{};
    bool pressed = false;
    // 0..1, follows `pressed` smoothly: the button's press animation.
    float glow = 0.0F;
    // A menu action's pad button sent at the press: its release goes to the same one, whatever the
    // menu shows by then.
    std::optional<platform::GamepadButton> menuButtonHeld{};
  };

  [[nodiscard]] static platform::Event connected();

  // Places the buttons for a window of this size in pixels; a finger holding one that moves is
  // released.
  void layout(float width, float height);
  // The part of the window the buttons live in (x, y, width, height), the DS format's lower half;
  // empty = the whole window. Applies from the next layout().
  void setArea(glm::vec4 area) { area_ = area; }
  // The player's size for the buttons (1 the default) and how opaque they are at most (1 the
  // default, which fades to a quiet outline when untouched; less makes both fainter). Apply from
  // the next layout().
  void setScale(float scale) { scale_ = scale; }
  void setOpacityScale(float opacity) { opacityScale_ = opacity; }

  // Turns a finger event into the presses and releases of the buttons it touches.
  void handle(const SDL_Event& event, std::vector<platform::Event>& out);

  // Lets go of every button (the window lost the focus, or the controls were hidden).
  void releaseAll(std::vector<platform::Event>& out);

  // Whether a finger is on a button: the pointer events of the same touch are not for the game.
  [[nodiscard]] bool holdsFinger() const { return !fingers_.empty() || stickFinger_.has_value(); }

  // The stick as drawn: where it rests, and while a finger holds it, its center and its knob.
  struct Stick {
    bool active = false;
    glm::vec2 center;
    glm::vec2 knob;
    float radius = 0.0F;
  };
  [[nodiscard]] const Stick& stick() const { return stick_; }
  // In the DS format's lower screen the stick is drawn only while the thumb holds it (it appears
  // where it is touched). Over a menu (or a fight, a fishing line...) the resting hint is not drawn
  // either: it would cover the menu's help bar.
  [[nodiscard]] bool stickShown() const {
    return stick_.active || (!(area_.z > 0.0F && area_.w > 0.0F) && careShown_);
  }
  [[nodiscard]] const std::vector<Control>& controls() const { return controls_; }
  void setAction(TouchAction action) {
    action_ = action;
    refreshPlacement();
  }
  // The commands (praise, scold, sleep) the player asked for since the last call.
  [[nodiscard]] std::vector<std::string> takeCommands() { return std::exchange(commands_, {}); }
  // Whether the care buttons (scold, sleep) are shown and take touches: in the field, not over a
  // menu.
  void setCareShown(bool shown) {
    careShown_ = shown;
    refreshPlacement();
  }
  [[nodiscard]] bool careShown() const { return careShown_; }
  // The most buttons a menu can ask for besides Back and Accept.
  static constexpr int MaxMenuActions = 3;
  // The actions the open menu's help bar has that only a pad could do (Refresh is the right
  // shoulder, ...): a touch button for each, shown only while they are set (empty = none), sending
  // that button of the virtual pad. A short list is for one menu: set it every frame from the open
  // menu.
  void setMenuActions(std::vector<platform::GamepadButton> actions) {
    if (actions.size() > static_cast<std::size_t>(MaxMenuActions)) {
      actions.resize(MaxMenuActions);
    }
    menuActions_ = std::move(actions);
  }
  [[nodiscard]] const std::vector<platform::GamepadButton>& menuActions() const {
    return menuActions_;
  }
  // The pad buttons a menu's declared actions (Ui::promptActions: "tab_next", "extra"...) ask the
  // touch controls for: the ones a thumb on the screen cannot already do (Accept and Back are the
  // hub and Back, the d-pad is the menu's touch, Select and Start are pills), in the order
  // shoulders first (Refresh, then the previous tab), then the face buttons; each once.
  // setMenuActions keeps the first MaxMenuActions of them.
  [[nodiscard]] static std::vector<platform::GamepadButton>
  buttonsOfActions(const input::ActionMap& map, const std::vector<std::string>& actions);
  // A menu (a modal screen of the UI) is open: the stick does not start from a touch, so the whole
  // screen is the menu's to touch (its tabs, lists and the action buttons above), not just the
  // right half.
  void setMenuOpen(bool open) { menuOpen_ = open; }
  [[nodiscard]] bool menuOpen() const { return menuOpen_; }
  // The index of the menu action a control stands for, or -1 if it is none.
  [[nodiscard]] static int menuIndex(const Control& control);
  // How far a finger reaches past a button's edge, in pixels (the buttons are used by feel): two
  // buttons whose edges are closer than twice this share fingers.
  [[nodiscard]] float reach() const { return reach_; }
  // A fight is on: the bag button (the menu button of the pad) shows.
  void setBattle(bool battle) { battle_ = battle; }
  // A menu is open in the DS format's lower half: it takes the whole half, so the stick and the
  // Select, Start and map pills are hidden (the confirm and back buttons stay).
  void setPanelMenu(bool open) { panelMenu_ = open; }
  [[nodiscard]] bool panelMenu() const { return panelMenu_; }
  // The DS panel's home (the map and the entries) fills its upper part: like a menu, it leaves the
  // stick the band under it.
  void setPanelHome(bool shown) { panelHome_ = shown; }
  [[nodiscard]] TouchAction action() const { return action_; }
  // Whether a control is shown and takes touches now (the fan's items only while it is open, back
  // only when useful).
  [[nodiscard]] bool active(const Control& control) const;
  [[nodiscard]] bool fanOpen() const { return open_; }

  // How visible the buttons are at a time in milliseconds: full while the player touches the
  // screen, and a quiet outline a few seconds after the last touch, so they do not cover the game.
  // Also eases every button's glow.
  [[nodiscard]] float opacity(std::uint64_t nowMs);

private:
  TouchAction action_ = TouchAction::Praise;
  std::vector<std::string> commands_;
  bool careShown_ = false;
  // The fan of care buttons is open.
  bool open_ = false;
  bool battle_ = false;
  bool panelMenu_ = false;
  bool panelHome_ = false;
  bool menuOpen_ = false;
  // The hub was pressed as the confirm button (a menu is up): its release is a gamepad one.
  bool hubAsConfirm_ = false;
  // Back was pressed to close the fan: its release is not a gamepad one.
  bool backAsClose_ = false;
  [[nodiscard]] static bool isFanItem(const Control& control);
  // With something to talk to, read or take in reach and the fan closed, the contextual bubble
  // takes the hub's place (the big button under the thumb) and the hub takes the bubble's: the
  // action first, the partner's device second. Over a menu every button moves to the window's
  // bottom row, clear of the menu's lists and help bar.
  void refreshPlacement();
  struct Placing {
    glm::vec2 center{0.0F};
    glm::vec2 size{0.0F};
  };
  enum class Placement : std::uint8_t { Field, Swapped, Menu };
  [[nodiscard]] static std::string menuCommand(int index);
  // Every control's place in the field and over a menu (the same order as controls_), and which one
  // is in use.
  std::vector<Placing> fieldRest_, menuRest_;
  std::optional<Placement> placement_;
  std::vector<platform::GamepadButton> menuActions_;
  std::uint64_t lastTouchMs_ = 0;
  std::uint64_t lastFrameMs_ = 0;
  bool touched_ = false;
  // The index of the control under a point, or -1.
  [[nodiscard]] int controlAt(glm::vec2 point) const;
  void setPressed(int index, bool down, std::vector<platform::Event>& out);
  void moveStick(glm::vec2 point, std::vector<platform::Event>& out);
  void releaseStick(std::vector<platform::Event>& out);

  glm::vec4 area_{0.0F};
  glm::vec4 laidArea_{0.0F};
  float scale_ = 1.0F;
  float laidScale_ = 1.0F;
  float opacityScale_ = 1.0F;
  float windowWidth_ = 0.0F;
  float windowHeight_ = 0.0F;
  float width_ = 0.0F;
  float height_ = 0.0F;
  float reach_ = 0.0F;
  std::vector<Control> controls_;
  // Finger id → the control it holds, while it holds one.
  std::unordered_map<std::uint64_t, int> fingers_;
  // The finger that holds the stick, and what the game was told about it.
  std::optional<std::uint64_t> stickFinger_;
  Stick stick_;
  glm::vec2 sentAxes_{0.0F};
  bool sentWalk_ = false;
};

// Draws the buttons of a TouchControls over the UI.
class TouchControlsDrawer final : public render::Drawer {
public:
  static core::Result<TouchControlsDrawer> create(render::Renderer& renderer,
                                                  TouchControls& controls);

  // The pictures of the big button, one per TouchAction (in that order), then the scold and the
  // sleep buttons'; empty ones fall back to the symbol.
  void setIcons(const std::array<render::TextureId, 11>& icons) {
    icons_ = icons;
    hasIcons_ = true;
  }
  void setVisible(bool visible) { visible_ = visible; }
  // A drawer that draws only the DS format's panel ground and hinge strip, to go under the UI: the
  // menus open on that panel.
  void setFrameOnly(bool frameOnly) { frameOnly_ = frameOnly; }
  // The battery icon in the top left corner (ds_layout.hpp batteryState: percent, +1000 while
  // charging; -1 hides it).
  void setBattery(int state) { battery_ = state; }
  // The DS format's lower half (panel background and the hinge strip), drawn even when the buttons
  // are hidden.
  void setDsLayout(const DsLayout& layout) { ds_ = layout; }
  [[nodiscard]] bool visible() const { return visible_; }

  void draw(render::DrawContext& context) override;

private:
  // The shapes the buttons are drawn with, white on transparent, tinted when drawn.
  struct Glyphs {
    render::TextureId disc, ring, cross, circle, square, triangle, letterL, menu, back, refresh;
  };

  void drawDsFrame(render::DrawContext& context);
  void drawBattery(render::DrawContext& context);

  TouchControlsDrawer(render::QuadBatch quads, render::TextureId white, TouchControls& controls,
                      Glyphs glyphs);

  render::QuadBatch quads_;
  render::TextureId white_;
  TouchControls* controls_;
  bool visible_ = true;
  bool frameOnly_ = false;
  int battery_ = -1;
  DsLayout ds_;
  std::array<render::TextureId, 11> icons_{};
  bool hasIcons_ = false;
  Glyphs glyphs_;
};

} // namespace dwe::app
