#pragma once

#include <CoreError.hpp>
#include <Ui.hpp>
#include <UiBackend.hpp>
#include <UiDesc.hpp>

#include <memory>

#include "RmlUiCalls.hpp"

namespace dwe::ui {

class SkinCatalog;
struct UiCore;

// The RmlUi + Lua backend: RmlUi documents (RML and RCSS) with their logic in sandboxed Lua. There
// may be one at a time, because RmlUi's state is global.
class RmlUiBackend final : public Backend {
public:
  // Starts RmlUi, the documents' Lua and the context the documents live in; fails without a file
  // system or while another one runs.
  static core::Result<std::unique_ptr<RmlUiBackend>> create(const UiDesc& desc);
  // The Ui over a backend made by create.
  static core::Result<std::unique_ptr<Ui>> createUi(const UiDesc& desc);
  // The backend of a Ui that createUi made, for this backend's tests and tools.
  [[nodiscard]] static RmlUiBackend& of(const Ui& ui);

  ~RmlUiBackend() override;

  [[nodiscard]] FrameCalls& frame() override { return frame_; }
  [[nodiscard]] ScreenCalls& screens() override { return screens_; }
  [[nodiscard]] LookCalls& look() override { return look_; }
  [[nodiscard]] HudFeedCalls& hudFeed() override { return hudFeed_; }
  [[nodiscard]] AddonCalls& addons() override { return addons_; }
  [[nodiscard]] InspectionCalls& inspection() override { return inspection_; }

  // Every skin the packs offer, hidden ones included (ui/skins/<id>/skin.yaml).
  [[nodiscard]] const SkinCatalog& skins() const;

private:
  explicit RmlUiBackend(std::unique_ptr<UiCore> core);

  std::unique_ptr<UiCore> core_;
  RmlUiFrame frame_;
  RmlUiScreens screens_;
  RmlUiLook look_;
  RmlUiHudFeed hudFeed_;
  RmlUiAddonHost addons_;
  RmlUiInspection inspection_;
};

} // namespace dwe::ui
