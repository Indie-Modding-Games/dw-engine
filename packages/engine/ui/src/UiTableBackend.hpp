#pragma once

#include <UiBackendEntry.hpp>

#include <dwe_ui_backend.h>

namespace dwe::ui {

// What ui::createUi makes a backend of dwe_ui_backend.h with: ui::Backend over the C table its
// entry point hands out (apps/docs/architecture/modules.md#c-header). The facets' calls go to the
// table where ABI 1.0 has them, the settings live in dwe (the host's contract table answers the
// backend), and what the table lacks (documents by name, the inspection of elements without a dev
// table) answers nothing. Only over the host tables UiBackendHost builds.
[[nodiscard]] BackendCreate tableBackend(dwe_ui_backend_entry_fn entry);

} // namespace dwe::ui
