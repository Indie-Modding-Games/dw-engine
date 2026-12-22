#pragma once

#include <sol/sol.hpp>

#include <string>
#include <string_view>

#include "scripting/ScriptHost.hpp"

// The UI's Lua API, one area per file: each function binds its area's functions into the UI's
// globals or into a document's environment.
namespace dwe::ui {
class AddonSandbox;
class ScriptedDocument;
} // namespace dwe::ui

namespace dwe::ui::scripting {

// The Element type: an element's text, prompts, classes, attributes, layout and focus.
void bindElementType(sol::state& state, const ScriptHost& host);

// The Event type a handler of an event attribute gets.
void bindEventType(sol::state& state);

// ui.send and ui.report. While an API function an addon called runs (AddonSandbox), the global
// ui.send sends as the addon.
void bindMessages(sol::table& api, const ScriptHost& host, const AddonSandbox& addons);

// Sends a command for ui.send; an addon's only when the game takes it from addons.
void sendCommand(lua_State* state, const ScriptHost& host, std::string_view name,
                 const sol::stack_object& value, bool asAddon);

// What the documents read of the game and the player's choices: ui.setting, ui.prompt, ui.device,
// ui.gamepad_family, ui.frames, ui.languages, ui.skins, ui.skin_name_key.
void bindSettings(sol::table& api, const ScriptHost& host);

// The text of a key (the global t) and ui.upper, ui.lower.
void bindText(sol::state& state, sol::table& api, const ScriptHost& host);

// The documents on screen: ui.show, ui.hide, ui.is_visible and the boxes' sounds, ui.cue.
void bindDocuments(sol::table& api, const ScriptHost& host);

// A document's ui.layout(option), which reads the options the skin sets on its screen.
void bindLayout(sol::environment& environment, const ScriptHost& host, const std::string& screen);

// A document's own `hooks` table, whose handlers go to that document.
void bindHooks(sol::environment& environment, ScriptedDocument& document);

} // namespace dwe::ui::scripting
