#pragma once

#include "scripting/ScriptHost.hpp"

namespace dwe::ui {

struct UiCore;

// What the documents' Lua reaches of the UI (the `ui` table): the commands and reports it hands
// the game, the settings, texts, prompts and skins it reads, and the documents it shows and hides.
[[nodiscard]] ScriptHost scriptHostOf(UiCore& ui);

} // namespace dwe::ui
