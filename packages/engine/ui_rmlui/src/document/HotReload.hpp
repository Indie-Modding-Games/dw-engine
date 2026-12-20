#pragma once

namespace dwe::ui {

struct UiCore;

// Hot reload (UiDesc::hotReload): every half second, the documents whose files changed load again,
// and an edited skin catalog loads every document again in the current skin.
void reloadChanged(UiCore& ui);

} // namespace dwe::ui
