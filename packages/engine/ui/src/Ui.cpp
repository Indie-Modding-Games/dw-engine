#include <CoreLog.hpp>
#include <Ui.hpp>

#include <RmlUi/Core/Core.h>

#include <memory>
#include <utility>

#include "UiCore.hpp"
#include "document/DpScale.hpp"
#include "document/ScriptBridge.hpp"
#include "scripting/ScriptedDocument.hpp"

namespace dwe::ui {
namespace {

// RmlUi's interfaces and factory are global, so there may be one Ui at a time. A Ui installs its
// system interface as it starts, and Rml::Shutdown takes it away when the Ui goes.
bool rmlInUse() {
  return Rml::GetSystemInterface() != nullptr;
}

} // namespace

core::Result<std::unique_ptr<Ui>> Ui::create(const UiDesc& desc) {
  if (desc.files == nullptr) {
    return core::fail("the UI needs a file system");
  }
  if (rmlInUse()) {
    return core::fail("there may be only one UI at a time");
  }
  auto vm = script::ScriptVm::create(desc.scripts);
  if (!vm) {
    return std::unexpected{vm.error()};
  }
  auto core = std::make_unique<UiCore>(desc, std::move(*vm));
  core->desc.scale = validScale(desc.scale).value_or(1.0F);
  core->rml.scripting =
      std::make_unique<Scripting>(*core->rml.vm, scriptHostOf(*core), core->rml.trust);
  if (auto started = startUi(*core); !started) {
    return std::unexpected{started.error()};
  }
  core::logInfo("RmlUi {} started", Rml::GetVersion());
  return std::unique_ptr<Ui>{new Ui{std::move(core)}};
}

Ui::Ui(std::unique_ptr<UiCore> core)
    : UiScreens{*core}, UiAddonHost{*core}, UiLook{*core}, UiHudFeed{*core}, UiFrame{*core},
      UiInspection{*core}, core_{std::move(core)} {}

Ui::~Ui() = default;

} // namespace dwe::ui
