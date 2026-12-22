#pragma once

#include <LocalizationCatalog.hpp>
#include <UiBackendEntry.hpp>
#include <UiDesc.hpp>
#include <UiHostServices.hpp>
#include <UiHostTables.hpp>

#include <memory>
#include <optional>

namespace dwe::ui {

// The host side of a backend: dwe's packs, log, clock, texts, input and drawing behind the host
// tables the backend reaches (HostTables). The Ui owns it and destroys it after the backend.
class UiBackendHost {
public:
  // Fails without a file system or the engine code rules, and when the app gives no texts and the
  // packs' English ones cannot be read.
  static Result<std::unique_ptr<UiBackendHost>> create(const UiDesc& desc);

  UiBackendHost(const UiBackendHost&) = delete;
  UiBackendHost& operator=(const UiBackendHost&) = delete;
  UiBackendHost(UiBackendHost&&) = delete;
  UiBackendHost& operator=(UiBackendHost&&) = delete;
  ~UiBackendHost();

  // The backend is about to end, and its screens with it: the game answers and takes nothing more
  // (ContractState::close). The backend's destroy may still call every host table.
  void close() { state_.contract.close(); }

  // What the backend starts with.
  [[nodiscard]] const BackendDesc& backendDesc() const { return backend_; }
  // The input UiFrame::tick hands the backend.
  [[nodiscard]] InputFeed& input() { return state_.input; }
  // The drawing Ui::setUpscaleCache and UiFrame::update reach.
  [[nodiscard]] RendererGfx& gfx() { return state_.gfx; }

private:
  UiBackendHost(const UiDesc& desc, std::optional<localization::Catalog> ownTexts);

  std::optional<localization::Catalog> ownTexts_;
  HostState state_;
  HostTables tables_;
  BackendDesc backend_;
};

} // namespace dwe::ui
