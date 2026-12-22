#pragma once

#include <UiHostTables.hpp>
#include <UiHostTypes.hpp>
#include <UiImageReference.hpp>

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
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

// A file's bytes the host lends (files->read) until this is gone: read without a copy.
class HostBytes {
public:
  HostBytes(const HostTables& host, const std::uint8_t* data, std::uint64_t size)
      : host_{&host}, data_{data}, size_{size} {}
  HostBytes(const HostBytes&) = delete;
  HostBytes& operator=(const HostBytes&) = delete;
  HostBytes(HostBytes&& other) noexcept
      : host_{other.host_}, data_{std::exchange(other.data_, nullptr)}, size_{other.size_} {}
  HostBytes& operator=(HostBytes&& other) noexcept;
  ~HostBytes();

  [[nodiscard]] std::span<const std::byte> bytes() const {
    return {reinterpret_cast<const std::byte*>(data_), static_cast<std::size_t>(size_)};
  }
  [[nodiscard]] std::string_view text() const {
    return {reinterpret_cast<const char*>(data_), static_cast<std::size_t>(size_)};
  }

private:
  const HostTables* host_;
  const std::uint8_t* data_;
  std::uint64_t size_;
};

// The packs, read by asset id over the host's files table: documents, styles, scripts, fonts,
// skins and images.
class HostFiles {
public:
  explicit HostFiles(const HostTables& host) : host_{&host} {}

  [[nodiscard]] Result<std::vector<std::byte>> read(const AssetId& id) const;
  // The same bytes lent by the host instead of copied, for a reader that only parses them.
  [[nodiscard]] Result<HostBytes> borrow(const AssetId& id) const;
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
