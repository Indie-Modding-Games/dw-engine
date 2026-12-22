#pragma once

#include <UiBackendEntry.hpp>

#include <dwe_ui_backend.h>

#include <memory>
#include <string>
#include <string_view>

namespace dwe::ui {

// What ui::createUi makes a backend of dwe_ui_backend.h with: ui::Backend over the C table its
// entry point hands out (apps/docs/architecture/modules.md#c-header). The facets' calls go to the
// table where the ABI has them, the settings live in dwe (the host's contract table answers the
// backend). A backend that hands out the documents extension (dwe_ui_documents.h) gets every call
// of ui::Backend through it; without, what the core table lacks (documents by name, the
// inspection of elements without a dev table) answers nothing. The table must pass
// checkBackendUiApi. Only over the host tables UiBackendHost builds; `library` stays open while the
// backend lives. `choice` is the `backend:` of the UI pack that asked for it: that pack's UI is the
// backend's own, so useUiAddon takes it from a backend without an addon table too.
[[nodiscard]] BackendCreate tableBackend(dwe_ui_backend_entry_fn entry,
                                         std::shared_ptr<void> library = {},
                                         std::string choice = {});

// The name a backend made by tableBackend gives in its table's info; empty for any other backend.
[[nodiscard]] std::string_view tableBackendName(const Backend& backend);

} // namespace dwe::ui
