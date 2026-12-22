#pragma once

#include <UiBackendEntry.hpp>

#include <dwe_ui_backend.h>

#include <memory>
#include <string>
#include <string_view>

namespace dwe::ui {

// The UI pack a backend runs for: the `backend:` its addon.yaml gives, empty for the game's own
// choice, and the asset folder of that addon.yaml, which the backend gets as pack_folder.
struct BackendPack {
  std::string choice;
  std::string folder;
};

// What ui::createUi makes a backend of dwe_ui_backend.h with: ui::Backend over the C table its
// entry point hands out (apps/docs/architecture/modules.md#c-header). The facets' calls go to the
// table where the ABI has them, the settings live in dwe (the host's contract table answers the
// backend). A backend that hands out the documents extension (dwe_ui_documents.h) gets every call
// of ui::Backend through it; without, what the core table lacks (documents by name, the
// inspection of elements without a dev table) answers nothing. The table must pass
// checkBackendUiApi. Only over the host tables UiBackendHost builds; `library` stays open while the
// backend lives. The UI of the pack that asked for the backend is the backend's own, so useUiAddon
// takes it from a backend without an addon table too.
[[nodiscard]] BackendCreate tableBackend(dwe_ui_backend_entry_fn entry,
                                         std::shared_ptr<void> library = {}, BackendPack pack = {});

// The name a backend made by tableBackend gives in its table's info; empty for any other backend.
[[nodiscard]] std::string_view tableBackendName(const Backend& backend);

} // namespace dwe::ui
