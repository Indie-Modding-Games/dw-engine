#pragma once

#include <ActionMap.hpp>
#include <CoreError.hpp>
#include <InputState.hpp>
#include <LocalizationCatalog.hpp>
#include <PlatformEvents.hpp>
#include <UiPromptGlyph.hpp>

#include <string>
#include <string_view>

namespace dwe::ui {

// The label of a control (see promptControl) as a family of gamepads labels it. Labels are
// player-facing text, so they come from the texts in the player's language
// (localization/<language>/prompt): "key:enter" is the key prompt.key.enter, and a family's own
// label of a gamepad button, such as "gamepad:south" on a PlayStation pad, is
// prompt.family.playstation.south, looked up first. Letters, digits and function keys without a
// label show as themselves ("A", "7", "F5"); any other control without one shows its name.
[[nodiscard]] std::string controlLabel(std::string_view control, platform::GamepadFamily family,
                                       const localization::Catalog& texts);

// The control that triggers an action on a kind of device, for button prompts: the first key or
// mouse button bound to it on keyboard and mouse, or the first gamepad button or stick —
// "key:enter", "mouse:left", "gamepad:south", "gamepad:left_stick". A modifier bound on both
// sides is named as the pair ("key:ctrl", "key:shift", "key:alt"). Empty when nothing on that
// device triggers the action. "control:gamepad:south" is that control on whatever device.
[[nodiscard]] std::string promptControl(const input::ActionMap& map, input::DeviceKind device,
                                        std::string_view action);

// The label of the control that triggers an action: promptControl, then controlLabel. Empty when
// nothing on that device triggers the action. The labels are words, never a maker's symbols (ADR
// 0014).
[[nodiscard]] std::string promptLabel(const input::ActionMap& map, input::DeviceKind device,
                                      platform::GamepadFamily family, std::string_view action,
                                      const localization::Catalog& texts);

// The control names of a key ("key:a", "key:f5", "key:enter") and of a gamepad button
// ("gamepad:south").
[[nodiscard]] std::string keyControl(platform::KeyCode key);
[[nodiscard]] std::string gamepadButtonControl(platform::GamepadButton button);

// The id of a family of gamepads in the labels and in the scripts
// (input::gamepad::FamilyTable).
[[nodiscard]] std::string_view gamepadFamilyName(platform::GamepadFamily family);

[[nodiscard]] FaceStyle faceStyleOf(platform::GamepadFamily family);

// The glyph of the control that triggers an action on the device in use.
[[nodiscard]] PromptGlyph promptGlyph(const input::ActionMap& map, input::DeviceKind device,
                                      platform::GamepadFamily family, std::string_view action,
                                      const localization::Catalog& texts);

} // namespace dwe::ui
