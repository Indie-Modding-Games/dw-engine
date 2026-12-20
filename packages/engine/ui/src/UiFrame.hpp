#pragma once

#include <InputState.hpp>
#include <PlatformEvents.hpp>
#include <UiBackendCalls.hpp>
#include <UiCommand.hpp>
#include <UiTypes.hpp>
#include <UiValue.hpp>

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::ui {

// The calls UiFrame forwards to the backend (Backend::frame).
class FrameCalls : public BackendCalls {
public:
  virtual bool handleEvent(const platform::Event& event) = 0;
  virtual void tick(const input::InputState& input, double seconds) = 0;
  virtual void update() = 0;
  [[nodiscard]] virtual bool capturesInput() const = 0;
  [[nodiscard]] virtual bool hasModal() const = 0;
  virtual void setDirectionsFree(bool free) = 0;
  [[nodiscard]] virtual std::vector<std::string> promptActions() const = 0;
  [[nodiscard]] virtual std::optional<ScreenArea> editingField() const = 0;
  [[nodiscard]] virtual std::vector<UiCommand> takeCommands() = 0;
  [[nodiscard]] virtual UiValue reported(std::string_view name) const = 0;
  [[nodiscard]] virtual std::vector<UiCue> takeCues() = 0;
  virtual void setSetting(std::string_view name, UiValue value) = 0;
  [[nodiscard]] virtual UiValue setting(std::string_view name) const = 0;
  virtual std::size_t fireEvent(std::string_view event, const UiArguments& table) = 0;
};

// What passes between the app and the Ui every frame: the platform's events and the input in, the
// layout and drawing, and the menus' commands, cues, reports, settings and events.
class UiFrame {
public:
  // Passes a platform event to the UI. Returns true when the UI took it, and the game must not see
  // it: clicks and wheel turns over the UI or while a modal document is shown, and the first
  // pointer position after a resize or a focus loss (the player did not move the mouse). A focus
  // loss releases the buttons held over the UI.
  bool handleEvent(const platform::Event& event);

  // Navigates the shown modal document with the input's actions, once per logic tick, and runs the
  // documents' on_tick handlers. Call it before the game's tick, so a `menu` press that opens the
  // menu is not also the game's.
  void tick(const input::InputState& input, double seconds);

  // Lays out the documents and records their geometry for the renderer. Once per frame, before
  // drawing. Until the skin's sprite sheet images are all loaded it also loads one ahead of its
  // first use.
  void update();

  // True while a modal document is shown: the game must ignore the input's actions.
  [[nodiscard]] bool capturesInput() const;

  // True while a modal document is shown, without the tick in which the UI took a navigation
  // command: the game's own shortcuts (the options' Select on a pad) still answer then.
  [[nodiscard]] bool hasModal() const;

  // The directions walk the partner instead of moving in the menus.
  void setDirectionsFree(bool free);

  // The actions the button prompts (element:set_prompt) of the top modal document show now, in the
  // document's order, each once: "confirm", "cancel", "tab_next"... The touch controls turn the
  // ones only a pad could do into buttons. Empty without a modal document.
  [[nodiscard]] std::vector<std::string> promptActions() const;

  using Area = ScreenArea;
  // The first visible element with the class "editing": the field the player writes in.
  [[nodiscard]] std::optional<Area> editingField() const;

  // The commands the menus sent since the last call, oldest first.
  [[nodiscard]] std::vector<UiCommand> takeCommands();

  // The latest value the documents reported under a name (ui.report), such as whether a menu page
  // shows a 3D model; none when no document reported it. Unlike a command it is a state the game
  // reads when it needs it, not a request it handles once.
  [[nodiscard]] UiValue reported(std::string_view name) const;

  // The cues of the menu actions since the last call, oldest first. Mouse clicks give none.
  [[nodiscard]] std::vector<UiCue> takeCues();

  // Publishes a value the menus can read with ui.setting(name), such as the current window mode.
  // Shown documents are told through their on_setting handler when it changes.
  void setSetting(std::string_view name, UiValue value);
  [[nodiscard]] UiValue setting(std::string_view name) const;

  // Fires an event of the UI API: every handler the loaded documents registered for it with
  // hooks.on runs with a copy of the table, `version` included. Returns how many ran.
  std::size_t fireEvent(std::string_view event, const UiArguments& table);

protected:
  explicit UiFrame(FrameCalls& calls) : calls_{calls} {}

private:
  FrameCalls& calls_;
};

} // namespace dwe::ui
