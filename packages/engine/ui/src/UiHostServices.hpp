#pragma once

#include <LocalizationCatalog.hpp>
#include <UiContractStore.hpp>
#include <UiDesc.hpp>
#include <UiHostFiles.hpp>
#include <UiHostTables.hpp>
#include <UiHostText.hpp>
#include <UiInputFeed.hpp>
#include <UiRendererGfx.hpp>
#include <VirtualFileSystem.hpp>

#include <chrono>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace dwe::ui {

// The services behind the host tables (UiBackendHost holds one of each).

// The mounted packs, with the game's rules of which packs provide engine code.
class PackFiles {
public:
  PackFiles(const assets::VirtualFileSystem& files, EngineCodeRules rules)
      : files_{&files}, rules_{rules} {}

  [[nodiscard]] Result<std::vector<std::byte>> read(std::string_view id) const;
  [[nodiscard]] std::optional<FileSource> find(std::string_view id) const;
  [[nodiscard]] const assets::VirtualFileSystem& files() const { return *files_; }
  [[nodiscard]] Result<void> checkEngineCode(std::uint32_t kind, std::string_view id) const;
  [[nodiscard]] Result<DrawnImage> loadImage(std::string_view reference) const;
  [[nodiscard]] Result<ImageSize> imageSize(std::string_view reference) const;

private:
  const assets::VirtualFileSystem* files_;
  EngineCodeRules rules_;
};

// The app's clock, or a steady clock from the host's start.
class AppClock {
public:
  explicit AppClock(std::function<double()> clock)
      : clock_{std::move(clock)}, start_{std::chrono::steady_clock::now()} {}

  [[nodiscard]] double seconds() const;

private:
  std::function<double()> clock_;
  std::chrono::steady_clock::time_point start_;
};

// What the host keeps for the backend's calls: the services, and what a call lends the backend
// until the next one (a file's bytes and an image until their release).
struct HostState {
  PackFiles files;
  AppClock time;
  // The player's texts; none in tests that read no text.
  const localization::Catalog* texts;
  InputFeed input;
  RendererGfx gfx;
  // The settings the game published and what the backend sent back, by the contract's keys.
  ContractStore contract;
  std::string error{};
  FileSource source{};
  std::map<const std::uint8_t*, std::vector<std::byte>> reads{};
  std::map<const std::uint8_t*, DrawnImage> images{};
  PromptGlyph glyph{};
  // A text longer than the caller's buffer, kept for the caller's second call with room for it
  // (by the request's key and arguments), so it is filled once.
  struct LongText {
    std::string key;
    std::vector<std::string> arguments;
    std::string text;
  };
  std::optional<LongText> longText{};
};

// The host tables over a state, which is their `user`, for a game with the given contract (or
// none).
[[nodiscard]] HostTables hostTables(HostState& state, const dwe_ui_contract* contract);

} // namespace dwe::ui
