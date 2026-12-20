#pragma once

#include <UiContractEntry.hpp>

#include <span>

namespace dwe::ui {

// The engine's own Lua API (scripting/), which every game's contract starts with: the ui table,
// hooks, t, document_name, the handlers a document defines, and the methods of its elements and
// events.
[[nodiscard]] std::span<const UiContractEntry> nativeUiContract();

} // namespace dwe::ui
