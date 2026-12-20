#pragma once

#include <ScriptVm.hpp>
#include <UiBackend.hpp>
#include <UiBackendEntry.hpp>
#include <UiHostTypes.hpp>

#include <memory>

#include "RmlUiCalls.hpp"

namespace dwe::ui {

class SkinCatalog;
struct UiCore;

// The RmlUi + Lua backend: RmlUi documents (RML and RCSS) with their logic in sandboxed Lua. There
// may be one at a time, because RmlUi's state is global.
class RmlUiBackend final : public Backend {
public:
  // Starts RmlUi, the documents' Lua (with the budgets scripts gives) and the context the documents
  // live in; fails while another one runs.
  static Result<std::unique_ptr<RmlUiBackend>> create(const BackendDesc& desc,
                                                      const script::ScriptLimits& scripts = {});
  // What ui::createUi makes this backend with.
  [[nodiscard]] static BackendCreate entry(script::ScriptLimits scripts = {});
  // This backend behind a Ui (Ui::backend) that entry made, for its tests and tools.
  [[nodiscard]] static RmlUiBackend& of(Backend& backend);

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
