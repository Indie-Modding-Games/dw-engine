#include "UiCore.hpp"

#include <RmlUi/Core/Core.h>

#include <string>
#include <utility>

#include "document/DpScale.hpp"

namespace dwe::ui {
namespace {

// RmlUi with the UI's interfaces, decorators, fonts, Lua API and texts.
core::Result<void> startRml(UiCore& ui) {
  if (auto started = ui.rml.start(); !started) {
    return started;
  }
  ui.minimap.install();
  if (auto fonts = ui.rml.fonts.install(*ui.desc.files, ui.rml.render); !fonts) {
    return fonts;
  }
  ui.rml.scripting->install();
  ui.rml.scripting->loadApi(*ui.desc.files);
  for (const UiEventSource& source : ui.rml.scripting->eventSources()) {
    ui.settings.addSource(source);
  }
  if (auto texts = ui.texts.load(ui.desc); !texts) {
    return texts;
  }
  ui.rml.fonts.setLanguage(ui.texts.catalog->language());
  MinimapDecorator::addMarkerImages(ui.rml.sources);
  return UiFonts::loadFaces(*ui.desc.files);
}

// The context the documents live in, at the window's size, in the default skin.
core::Result<void> startContext(UiCore& ui) {
  ui.rml.context = Rml::CreateContext(std::string{UiContextName}, {ui.desc.width, ui.desc.height});
  if (ui.rml.context == nullptr) {
    return core::fail("could not create the UI context");
  }
  applySize(ui, ui.desc.width, ui.desc.height);
  ui.look.skins = SkinCatalog::load(*ui.desc.files);
  ui.look.sources = SkinCatalog::sourceFingerprint(*ui.desc.files);
  ui.look.styler.use(ui.look.skins.find(ui.look.skins.defaultSkin()));
  ui.look.warming = ui.look.styler.spriteImages();
  applyCursor(ui);
  return {};
}

} // namespace

UiCore::UiCore(const UiDesc& uiDesc, std::unique_ptr<script::ScriptVm> scripts)
    : desc{uiDesc}, rml{uiDesc, std::move(scripts)}, look{*uiDesc.files} {}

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

core::Result<void> startUi(UiCore& ui) {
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
