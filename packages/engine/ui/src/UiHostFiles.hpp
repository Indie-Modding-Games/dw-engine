#pragma once

#include <UiHostTypes.hpp>
#include <UiImageReference.hpp>

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace dwe::ui {

// The file that provides an asset in the packs: the pack whose file won, the file's path in that
// pack (`ui/menu/menu.rml`), its name (`menu.rml`) and its extension (`.rml`).
struct FileSource {
  std::string pack;
  std::string file;
  std::string fileName;
  std::string extension;
};

// The packs, read by asset id: documents, styles, scripts, fonts, skins and images.
class HostFiles {
public:
  HostFiles() = default;
  HostFiles(const HostFiles&) = delete;
  HostFiles& operator=(const HostFiles&) = delete;
  HostFiles(HostFiles&&) = delete;
  HostFiles& operator=(HostFiles&&) = delete;
  virtual ~HostFiles() = default;

  [[nodiscard]] virtual Result<std::vector<std::byte>> read(const AssetId& id) const = 0;
  // The file that wins an id, or nullopt when no pack has it.
  [[nodiscard]] virtual std::optional<FileSource> find(const AssetId& id) const = 0;
  // Every id the packs have.
  [[nodiscard]] virtual std::vector<AssetId> ids() const = 0;
  // Whether the Lua script, or the document whose inline Lua, an id names may run as the engine:
  // only the base and remaster layers provide such code. The error names the pack and its layer.
  [[nodiscard]] virtual Result<void> checkEngineScript(const AssetId& id) const = 0;
  [[nodiscard]] virtual Result<void> checkEngineDocument(const AssetId& id) const = 0;
  // An image decoded as the UI draws it, and its drawn size from the file's header only.
  [[nodiscard]] virtual Result<DrawnImage> loadImage(const ImageReference& reference) const = 0;
  [[nodiscard]] virtual Result<ImageSize> imageSize(const ImageReference& reference) const = 0;
};

} // namespace dwe::ui
