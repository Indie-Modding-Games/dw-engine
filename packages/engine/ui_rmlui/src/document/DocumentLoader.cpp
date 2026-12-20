#include "document/DocumentLoader.hpp"

#include <UiHostTypes.hpp>

#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/Factory.h>

#include <algorithm>
#include <format>
#include <map>
#include <utility>

#include "BackendMessages.hpp"
#include "UiCore.hpp"

namespace dwe::ui {
namespace {

// A copy of the style sheet a document's own links and <style> give it.
Rml::SharedPtr<Rml::StyleSheetContainer> ownSheetOf(const Rml::ElementDocument& document) {
  const Rml::StyleSheetContainer* own = document.GetStyleSheetContainer();
  const Rml::StyleSheetContainer none;
  return own != nullptr ? own->CombineStyleSheetContainer(none)
                        : Rml::MakeShared<Rml::StyleSheetContainer>();
}

// What RmlUi made of a document's file, and what the load read.
struct LoadedFile {
  ScriptedDocument* document = nullptr;
  std::map<std::string, std::size_t> read;
};

Result<LoadedFile> loadFile(UiCore& ui, const std::string& path) {
  RmlRuntime& rml = ui.rml;
  rml.files.startRecording();
  // RmlUi caches templates by path and by name, and a cached one is not read again: a mod's
  // template that an earlier load read would reach this document unseen by the trust, and its
  // event attributes would run as the engine's. Emptying the cache makes every load read, and so
  // judge, the templates it uses.
  Rml::Factory::ClearTemplateCache();
  rml.trust.beginLoad(path);
  Rml::ElementDocument* loaded = rml.context->LoadDocument(path);
  Result<void> ownCode = rml.trust.endLoad();
  auto read = rml.files.stopRecording();
  auto* document = dynamic_cast<ScriptedDocument*>(loaded);
  if (document == nullptr) {
    if (loaded != nullptr) {
      rml.context->UnloadDocument(loaded);
    }
    return fail(std::format("could not load the document {}", path));
  }
  // A document that read a mod's template while loading loses its own code, also the handlers
  // made before.
  if (document->ownCode()) {
    document->setOwnCode(std::move(ownCode));
  }
  return LoadedFile{.document = document, .read = std::move(read)};
}

} // namespace

void clearRmlCaches() {
  Rml::Factory::ClearStyleSheetCache();
  Rml::Factory::ClearTemplateCache();
}

Result<Document> loadDetached(UiCore& ui, std::string_view name, const AssetId& screenAsset) {
  const AssetId asset = ui.look.styler.documentOf(name, screenAsset);
  const std::optional<FileSource> source = ui.host.files.find(asset);
  if (!source) {
    return fail(std::format("no document {} in the packs", asset.str()));
  }
  const std::string path = asset.str() + source->extension;
  auto loaded = loadFile(ui, path);
  if (!loaded) {
    return std::unexpected{loaded.error()};
  }
  ScriptedDocument* document = loaded->document;
  document->setName(name);
  applyLanguage(*document, ui.host.text);
  ui.minimap.showName(*document, ui.host.text, ui.layout.wholeWords);
  Document loadedDocument{.element = document,
                          .asset = asset,
                          .screenAsset = screenAsset,
                          .ownSheet = ownSheetOf(*document),
                          .path = path,
                          .documentFiles = std::move(loaded->read),
                          .files = {},
                          .placement = {}};
  applySkin(ui, loadedDocument);
  return loadedDocument;
}

void applySkin(UiCore& ui, Document& document) {
  const std::vector<std::string> lookFiles =
      ui.look.styler.style(*document.element, document.element->name(), *document.ownSheet);
  document.files = document.documentFiles;
  for (const std::string& path : lookFiles) {
    document.files.insert_or_assign(path, ui.rml.files.fingerprint(path).value_or(0));
  }
}

Result<void> loadDocument(UiCore& ui, std::string_view name, const AssetId& asset) {
  auto loaded = loadDetached(ui, name, asset);
  if (!loaded) {
    return std::unexpected{loaded.error()};
  }
  if (Document* old = ui.documents.find(name)) {
    std::erase(ui.documents.modalStack, name);
    ui.rml.context->UnloadDocument(old->element);
  }
  ui.documents.entries.insert_or_assign(std::string{name}, std::move(*loaded));
  ui.markers.markStale();
  return {};
}

Result<void> reloadDocument(UiCore& ui, const std::string& name) {
  auto fresh = loadDetached(ui, name, ui.documents.find(name)->screenAsset);
  if (!fresh) {
    return fail(formatMessage(messages::DocumentReloadFailed, name, fresh.error().message));
  }
  swapIn(ui, name, std::move(*fresh));
  return {};
}

void swapIn(UiCore& ui, const std::string& name, Document fresh) {
  Documents& documents = ui.documents;
  Document& old = *documents.find(name);
  const bool visible = old.element->IsVisible();
  const auto place = std::ranges::find(documents.modalStack, name);
  const bool modal = place != documents.modalStack.end();
  ui.rml.context->UnloadDocument(old.element);
  old = std::move(fresh);
  ui.markers.markStale();
  ui.host.log.info("{}", formatMessage(messages::DocumentReloaded, name));
  if (!visible) {
    return;
  }
  if (!modal) {
    old.element->Show(Rml::ModalFlag::None, Rml::FocusFlag::None);
  } else {
    // The documents above it in the stack are shown again after it, so they stay in front.
    for (auto above = place; above != documents.modalStack.end(); ++above) {
      documents.find(*above)->element->Show(Rml::ModalFlag::Modal, Rml::FocusFlag::Auto);
    }
  }
  old.element->callHandler("on_show", UiArguments{});
}

} // namespace dwe::ui
