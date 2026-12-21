#include <DpScale.hpp>
#include <RmlUiBackend.hpp>
#include <UiHostTypes.hpp>

#include <RmlUi/Core/Core.h>

#include <functional>
#include <memory>
#include <string_view>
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

Result<std::unique_ptr<RmlUiBackend>> RmlUiBackend::create(const BackendDesc& desc,
                                                           const script::ScriptLimits& scripts) {
  if (rmlInUse()) {
    return fail("there may be only one UI at a time");
  }
  auto vm = script::ScriptVm::create(scripts);
  if (!vm) {
    return std::unexpected{vm.error()};
  }
  auto core = std::make_unique<UiCore>(desc, std::move(*vm));
  core->desc.scale = validScale(desc.scale).value_or(1.0F);
  core->rml.scripting = std::make_unique<Scripting>(*core->rml.vm, scriptHostOf(*core),
                                                    core->rml.trust, core->host.log);
  if (auto started = startUi(*core); !started) {
    return std::unexpected{started.error()};
  }
  core->host.log.info("RmlUi {} started", Rml::GetVersion());
  return std::unique_ptr<RmlUiBackend>{new RmlUiBackend{std::move(core)}};
}

BackendCreate RmlUiBackend::entry(script::ScriptLimits scripts) {
  return [scripts](const BackendDesc& desc) -> Result<std::unique_ptr<Backend>> {
    auto backend = create(desc, scripts);
    if (!backend) {
      return std::unexpected{backend.error()};
    }
    return std::unique_ptr<Backend>{std::move(*backend)};
  };
}

RmlUiBackend& RmlUiBackend::of(Backend& backend) {
  return static_cast<RmlUiBackend&>(backend);
}

RmlUiBackend::RmlUiBackend(std::unique_ptr<UiCore> core)
    : core_{std::move(core)}, frame_{*core_}, screens_{*core_}, look_{*core_}, hudFeed_{*core_},
      addons_{*core_}, inspection_{*core_} {}

RmlUiBackend::~RmlUiBackend() = default;

void RmlUiBackend::routeMessages(MessageSink* sink) {
  core_->queue.route(sink);
  core_->addons.commandFilter =
      sink != nullptr ? std::function<bool(std::string_view)>{[](std::string_view) { return true; }}
                      : nullptr;
}

const SkinCatalog& RmlUiBackend::skins() const {
  return core_->look.skins;
}

} // namespace dwe::ui
