#pragma once

#include <ScriptVm.hpp>
#include <UiBackend.hpp>
#include <UiBackendEntry.hpp>
#include <UiHostTypes.hpp>

#include <dwe_ui_backend.h>

#include <cstdint>
#include <memory>

#include "RmlUiCalls.hpp"

namespace dwe::ui {

class MessageSink;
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
  // Sends what the documents send (commands, reports, cues) to a sink instead of the queues the
  // facets take, and leaves to the sink which addon commands go; nullptr turns that off.
  void routeMessages(MessageSink* sink);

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

// The static entry of dwe_ui_backend.h for this backend: hands out its C table.
extern "C" int dwe_ui_backend_entry_rmlui(std::uint32_t host_abi, const dwe_ui_host* host,
                                          const dwe_ui_backend_api** out, char* error,
                                          std::uint32_t error_cap);
