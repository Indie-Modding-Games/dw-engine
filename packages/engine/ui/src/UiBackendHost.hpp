#pragma once

#include <LocalizationCatalog.hpp>
#include <UiBackendEntry.hpp>
#include <UiDesc.hpp>
#include <UiHost.hpp>
#include <UiInputFeed.hpp>
#include <UiRendererGfx.hpp>

#include <memory>
#include <optional>

namespace dwe::ui {

// The host side of a backend: dwe's packs, log, clock, texts and input behind the host interfaces
// the backend reaches (UiHost). The Ui owns it and destroys it after the backend.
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

  // What the backend starts with.
  [[nodiscard]] const BackendDesc& backendDesc() const { return backend_; }
  // The input UiFrame::tick hands the backend.
  [[nodiscard]] InputFeed& input() { return input_; }
  // The drawing Ui::setUpscaleCache reaches.
  [[nodiscard]] RendererGfx& gfx() { return gfx_; }

private:
  UiBackendHost(const UiDesc& desc, std::optional<localization::Catalog> ownTexts);

  std::optional<localization::Catalog> ownTexts_;
  std::unique_ptr<HostFiles> files_;
  std::unique_ptr<HostLog> log_;
  std::unique_ptr<HostTime> time_;
  std::unique_ptr<HostText> text_;
  InputFeed input_;
  RendererGfx gfx_;
  UiHost host_;
  BackendDesc backend_;
};

} // namespace dwe::ui
