#pragma once

#include <LocalizationCatalog.hpp>
#include <UiDesc.hpp>
#include <UiHost.hpp>
#include <VirtualFileSystem.hpp>

#include <chrono>
#include <functional>
#include <utility>

namespace dwe::ui {

// The host interfaces over dwe's services (UiBackendHost holds one of each).

// The mounted packs, with the game's rules of which packs provide engine code.
class PackFiles final : public HostFiles {
public:
  PackFiles(const assets::VirtualFileSystem& files, EngineCodeRules rules)
      : files_{&files}, rules_{rules} {}

  [[nodiscard]] Result<std::vector<std::byte>> read(const AssetId& id) const override;
  [[nodiscard]] std::optional<FileSource> find(const AssetId& id) const override;
  [[nodiscard]] std::vector<AssetId> ids() const override;
  [[nodiscard]] Result<void> checkEngineScript(const AssetId& id) const override;
  [[nodiscard]] Result<void> checkEngineDocument(const AssetId& id) const override;
  [[nodiscard]] Result<DrawnImage> loadImage(const ImageReference& reference) const override;
  [[nodiscard]] Result<ImageSize> imageSize(const ImageReference& reference) const override;

private:
  const assets::VirtualFileSystem* files_;
  EngineCodeRules rules_;
};

// The process log.
class ProcessLog final : public HostLog {
public:
  void write(LogLevel level, std::string_view message) const override;
};

// The app's clock, or a steady clock from the host's start.
class AppClock final : public HostTime {
public:
  explicit AppClock(std::function<double()> clock)
      : clock_{std::move(clock)}, start_{std::chrono::steady_clock::now()} {}

  [[nodiscard]] double seconds() const override;

private:
  std::function<double()> clock_;
  std::chrono::steady_clock::time_point start_;
};

// A catalog of the player's texts.
class CatalogText final : public HostText {
public:
  explicit CatalogText(const localization::Catalog& texts) : texts_{&texts} {}

  [[nodiscard]] std::string text(std::string_view key,
                                 std::span<const TextArgument> arguments) const override;
  using HostText::text;
  [[nodiscard]] std::string_view language() const override;
  [[nodiscard]] std::vector<std::string> languages() const override;
  [[nodiscard]] std::string languageInUse() const override;
  [[nodiscard]] std::string upperCase(std::string_view text,
                                      std::string_view language) const override;
  [[nodiscard]] std::string lowerCase(std::string_view text,
                                      std::string_view language) const override;
  [[nodiscard]] std::string numberText(double value) const override;

private:
  const localization::Catalog* texts_;
};

} // namespace dwe::ui
