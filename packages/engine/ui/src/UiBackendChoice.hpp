#pragma once

#include <UiBackendEntry.hpp>

#include <dwe_ui_backend.h>

#include <filesystem>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>

namespace dwe::assets {
class VirtualFileSystem;
} // namespace dwe::assets

namespace dwe::ui {

struct UiAddon;

// A backend linked into the game (the DWE_UI_BACKENDS list) and its static entry.
struct LinkedBackend {
  std::string_view name;
  dwe_ui_backend_entry_fn entry = nullptr;
};

// A backend's shared library the game opened (DWE_UI_PLUGINS): its entry, and the library, which
// stays open while anything holds it.
struct BackendPlugin {
  dwe_ui_backend_entry_fn entry = nullptr;
  std::shared_ptr<void> library;
};

// Opens a backend's shared library and finds its dwe_ui_backend_entry.
[[nodiscard]] Result<BackendPlugin> openBackendPlugin(const std::filesystem::path& file);

// What a UI pack asks for: the `backend:` of its addon.yaml (empty: the default), a linked
// backend's name or a library file next to the addon.yaml.
struct BackendWish {
  std::string backend;
  // The addon's folder on disk, where a library file is looked for; empty when the addon is not
  // in a folder (an archived pack cannot hold a library).
  std::filesystem::path folder;
  // The same folder among the game's files, whatever holds the pack; the backend reads its UI
  // there.
  std::string assets{};
  // Whether a library file may be opened (the game: DWE_UI_PLUGINS); without, a file is refused.
  bool plugins = false;
};

// The wish of a whole UI addon: its backend, and its folder when a pack on disk holds its
// addon.yaml.
[[nodiscard]] BackendWish backendWishOf(const assets::VirtualFileSystem& files,
                                        const UiAddon& addon);

// Makes the backend a pack wishes for, or the first linked one (the built-in default). A wish that
// cannot be met (an unknown name, a library missing or refused: another ABI major, a ui_api range
// without the game's version, another contract) writes one line to `warn` and the default is made
// instead; it never stops the game.
[[nodiscard]] BackendCreate chooseBackend(std::span<const LinkedBackend> linked,
                                          const BackendWish& wish,
                                          std::function<void(std::string_view)> warn = {});

} // namespace dwe::ui
