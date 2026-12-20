#include <CoreLog.hpp>
#include <DpScale.hpp>
#include <RmlUiBackend.hpp>

#include <RmlUi/Core/Core.h>

#include <memory>
#include <utility>

#include "SkinCatalog.hpp"
#include "UiCore.hpp"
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

core::Result<std::unique_ptr<RmlUiBackend>> RmlUiBackend::create(const UiDesc& desc) {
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
  return std::unique_ptr<RmlUiBackend>{new RmlUiBackend{std::move(core)}};
}

core::Result<std::unique_ptr<Ui>> RmlUiBackend::createUi(const UiDesc& desc) {
  auto backend = create(desc);
  if (!backend) {
    return std::unexpected{backend.error()};
  }
  return std::make_unique<Ui>(std::move(*backend));
}

RmlUiBackend& RmlUiBackend::of(const Ui& ui) {
  return static_cast<RmlUiBackend&>(ui.backend());
}

RmlUiBackend::RmlUiBackend(std::unique_ptr<UiCore> core)
    : core_{std::move(core)}, frame_{*core_}, screens_{*core_}, look_{*core_}, hudFeed_{*core_},
      addons_{*core_}, inspection_{*core_} {}

RmlUiBackend::~RmlUiBackend() = default;

const SkinCatalog& RmlUiBackend::skins() const {
  return core_->look.skins;
}

} // namespace dwe::ui
