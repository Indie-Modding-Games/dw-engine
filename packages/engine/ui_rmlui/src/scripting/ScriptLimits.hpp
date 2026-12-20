#pragma once

#include <cstddef>
#include <string_view>

namespace dwe::ui {

// The longest name (element id, class, document, command, setting) and text a script may pass to
// the UI, in bytes.
inline constexpr std::size_t MaxScriptName = 256;
inline constexpr std::size_t MaxScriptText = std::size_t{64} * 1024;
// The most placeholder values one call of t() may pass.
inline constexpr std::size_t MaxTextArguments = 16;
// The most arguments one ui.show passes to the document it shows.
inline constexpr std::size_t MaxShowArguments = 16;
// The global function that gives the text of a key: t(key[, {name = value}]).
inline constexpr std::string_view TextFunction = "t";
// The table of the UI's functions (ui.send, ui.setting...).
inline constexpr std::string_view UiTable = "ui";
// The table of a document's event handlers: hooks.on(event, handler), hooks.off(event, handler).
inline constexpr std::string_view HooksTable = "hooks";
// The most handlers one document may register with hooks.on.
inline constexpr std::size_t MaxDocumentHooks = 64;
// The folder of the UI API's Lua (ui/api/<namespace>.lua): run once with the UI's globals before
// any document, so every document's environment holds a copy of its tables.
inline constexpr std::string_view ApiFolder = "ui/api/";

} // namespace dwe::ui
