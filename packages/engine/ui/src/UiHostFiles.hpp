#pragma once

#include <UiHostTables.hpp>
#include <UiHostTypes.hpp>
#include <UiImageReference.hpp>

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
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

// The packs, read by asset id over the host's files table: documents, styles, scripts, fonts,
// skins and images.
class HostFiles {
public:
  explicit HostFiles(const HostTables& host) : host_{&host} {}

  [[nodiscard]] Result<std::vector<std::byte>> read(const AssetId& id) const;
  // The file that wins an id, or nullopt when no pack has it.
  [[nodiscard]] std::optional<FileSource> find(const AssetId& id) const;
  // Every id the packs have that starts with the prefix, in the packs' order.
  [[nodiscard]] std::vector<AssetId> ids(std::string_view prefix = {}) const;
  // Whether the Lua script, or the document whose inline Lua, an id names may run as the engine:
  // only the base and remaster layers provide such code. The error names the pack and its layer.
  [[nodiscard]] Result<void> checkEngineScript(const AssetId& id) const;
  [[nodiscard]] Result<void> checkEngineDocument(const AssetId& id) const;
  // An image decoded as the UI draws it, and its drawn size from the file's header only.
  [[nodiscard]] Result<DrawnImage> loadImage(const ImageReference& reference) const;
  [[nodiscard]] Result<ImageSize> imageSize(const ImageReference& reference) const;

private:
  [[nodiscard]] Result<void> checkEngineCode(std::uint32_t kind, const AssetId& id) const;

  const HostTables* host_;
};

// The message of the host's last failed call, as an error.
[[nodiscard]] Error hostError(const HostTables& host);

} // namespace dwe::ui
