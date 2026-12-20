#include "UiCore.hpp"

#include <DpScale.hpp>
#include <UiHostTypes.hpp>

#include <RmlUi/Core/Core.h>

#include <string>
#include <utility>

namespace dwe::ui {
namespace {

// RmlUi with the UI's interfaces, decorators, fonts, Lua API and texts.
Result<void> startRml(UiCore& ui) {
  if (auto started = ui.rml.start(); !started) {
    return started;
  }
  ui.minimap.install();
  if (auto fonts = ui.rml.fonts.install(ui.host.files, ui.rml.render); !fonts) {
    return fonts;
  }
  ui.rml.scripting->install();
  ui.rml.scripting->loadApi(ui.host);
  for (const UiEventSource& source : ui.rml.scripting->eventSources()) {
    ui.settings.addSource(source);
  }
  ui.rml.fonts.setLanguage(ui.host.text.language());
  MinimapDecorator::addMarkerImages(ui.rml.sources);
  return UiFonts::loadFaces(ui.host.files);
}

// The context the documents live in, at the window's size, in the default skin.
Result<void> startContext(UiCore& ui) {
  ui.rml.context = Rml::CreateContext(std::string{UiContextName}, {ui.desc.width, ui.desc.height});
  if (ui.rml.context == nullptr) {
    return fail("could not create the UI context");
  }
  applySize(ui, ui.desc.width, ui.desc.height);
  ui.look.skins = SkinCatalog::load(ui.host);
  ui.look.sources = SkinCatalog::sourceFingerprint(ui.host.files);
  ui.look.styler.use(ui.look.skins.find(ui.look.skins.defaultSkin()));
  ui.look.warming = ui.look.styler.spriteImages();
  applyCursor(ui);
  return {};
}

} // namespace

UiCore::UiCore(const BackendDesc& backendDesc, std::unique_ptr<script::ScriptVm> scripts)
    : desc{backendDesc}, host{*backendDesc.host}, rml{backendDesc, std::move(scripts)},
      look{*backendDesc.host}, documents{backendDesc.host->log}, pointer{backendDesc.host->time},
      minimap{backendDesc.host->log} {
  menu.device = host.input.deviceInUse();
}

UiCore::~UiCore() {
  if (rml.context != nullptr) {
    Rml::RemoveContext(std::string{UiContextName});
  }
  // Style sheets hold RmlUi's textures and decorators: they go before RmlUi too.
  documents.entries.clear();
  look.styler.use(nullptr);
  rml.scripting.reset();
  rml.vm.reset();
  Rml::Shutdown();
}

void showScreen(UiCore& ui, std::string_view screen, bool modal, const UiArguments& arguments) {
  ui.documents.show(screen, modal, arguments, ui.menu.navigation);
}

Result<void> startUi(UiCore& ui) {
  if (auto started = startRml(ui); !started) {
    return started;
  }
  return startContext(ui);
}

void applySize(UiCore& ui, int width, int height) {
  ui.desc.width = width;
  ui.desc.height = height;
  ui.rml.context->SetDimensions({width, height});
  const float ratio = dpRatioFor(width, height, ui.desc.scale);
  ui.rml.fonts.setDpRatio(ratio);
  ui.rml.context->SetDensityIndependentPixelRatio(ratio);
}

} // namespace dwe::ui
