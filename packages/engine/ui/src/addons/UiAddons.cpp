#include "addons/UiAddons.hpp"

#include <dwe/core/log.hpp>
#include <dwe/core/message.hpp>

#include <RmlUi/Core/ElementDocument.h>

#include <algorithm>
#include <cstddef>
#include <format>
#include <utility>

#include "UiCore.hpp"
#include "document/DocumentLoader.hpp"
#include "messages.hpp"

namespace dwe::ui {
namespace {

// A document an addon brings: the screen (or name) it is kept under, the name it is known by and
// its asset.
struct WantedDocument {
  std::string key;
  std::string name;
  assets::AssetId asset;
};

using LoadedDocuments = std::vector<std::pair<std::string, Document>>;

// A screen shown now, and how.
struct ShownScreen {
  std::string screen;
  bool modal = false;
  std::size_t stackPlace = 0;
};

core::Result<void> checkAddon(const UiAddon& addon, UiAddonType type, std::string_view wrongType) {
  if (addon.type != type) {
    return core::fail(core::formatMessage(wrongType, addon.id));
  }
  if (!addon.uiApi.contains(CurrentUiApiVersion)) {
    return core::fail(core::formatMessage(messages::UiAddonWantsOtherApi, addon.id,
                                          uiApiRangeText(addon.uiApi),
                                          uiApiVersionText(CurrentUiApiVersion)));
  }
  return {};
}

// The code that runs sandboxed: the UI addon's and the plugins'.
void allowAddonCode(UiCore& ui) {
  CodeTrust& trust = ui.rml.trust;
  trust.forgetAddons();
  if (!ui.addons.folder.empty()) {
    trust.allowAddon(ui.addons.folder);
  }
  for (const UiPlugin& plugin : ui.addons.plugins) {
    trust.allowAddon(plugin.folder);
  }
}

// Loads every document an addon brings, detached; if any cannot load, none is kept.
core::Result<LoadedDocuments> loadAddonDocuments(UiCore& ui, const UiAddon& addon,
                                                 const std::vector<WantedDocument>& wanted) {
  LoadedDocuments fresh;
  std::string errors;
  for (const WantedDocument& document : wanted) {
    auto loaded = loadDetached(ui, document.name, document.asset);
    if (!loaded) {
      errors += (errors.empty() ? "" : "; ") + loaded.error().message;
      continue;
    }
    fresh.emplace_back(document.key, std::move(*loaded));
  }
  if (!errors.empty()) {
    for (const auto& [key, document] : fresh) {
      ui.rml.context->UnloadDocument(document.element);
    }
    allowAddonCode(ui);
    return core::fail(core::formatMessage(messages::UiAddonFailed, addon.id, errors));
  }
  return fresh;
}

// Which of these screens show now, the modal ones in the order they were opened.
std::vector<ShownScreen> shownScreens(const Documents& documents,
                                      const std::vector<std::string>& screens) {
  std::vector<ShownScreen> shown;
  for (const std::string& screen : screens) {
    if (!documents.isVisible(screen)) {
      continue;
    }
    const auto place = std::ranges::find(documents.modalStack, documents.documentOf(screen));
    shown.push_back(
        ShownScreen{.screen = screen,
                    .modal = place != documents.modalStack.end(),
                    .stackPlace = static_cast<std::size_t>(place - documents.modalStack.begin())});
  }
  std::ranges::stable_sort(shown, {}, &ShownScreen::stackPlace);
  return shown;
}

// The screens the current UI maps and the ones the new documents show.
std::vector<std::string> switchedScreens(const Documents& documents, const DocumentMap& fresh) {
  std::vector<std::string> screens;
  screens.reserve(documents.screens.size() + fresh.size());
  for (const auto& [screen, document] : documents.screens) {
    screens.push_back(screen);
  }
  for (const auto& [screen, document] : fresh) {
    if (!documents.screens.contains(screen)) {
      screens.push_back(screen);
    }
  }
  return screens;
}

// Makes these documents, loaded detached and named "<addon>.<screen>", show their screens in place
// of the ones the current UI shows them with; the screens they leave go back to the default UI's.
// The screens shown before show again, the same way, in the new documents.
void switchUi(UiCore& ui, std::string id, std::string folder, DocumentMap fresh) {
  Documents& documents = ui.documents;
  const std::vector<ShownScreen> shown = shownScreens(documents, switchedScreens(documents, fresh));
  for (const ShownScreen& screen : shown) {
    documents.hide(screen.screen);
  }
  for (const auto& [screen, name] : documents.screens) {
    if (Document* old = documents.find(name)) {
      ui.rml.context->UnloadDocument(old->element);
      documents.entries.erase(name);
    }
  }
  documents.screens.clear();
  for (auto& [screen, document] : fresh) {
    std::string name = std::string{document.element->name()};
    documents.entries.insert_or_assign(name, std::move(document));
    documents.screens.insert_or_assign(screen, std::move(name));
  }
  ui.addons.id = std::move(id);
  ui.addons.folder = std::move(folder);
  allowAddonCode(ui);
  ui.markers.markStale();
  for (const ShownScreen& screen : shown) {
    showScreen(ui, screen.screen, screen.modal, {});
  }
}

// A plugin's document's name: "<id>.<its path in the folder, dots for slashes>", such as
// "clock.document" or "clock.corner.document".
std::string pluginDocumentName(const UiAddon& addon, const assets::AssetId& document) {
  std::string path = document.str().substr(addon.folder.size() + 1);
  std::ranges::replace(path, '/', '.');
  return std::format("{}.{}", addon.id, path);
}

} // namespace

core::Result<void> useUiAddon(UiCore& ui, const UiAddon& addon) {
  if (auto fit = checkAddon(addon, UiAddonType::Ui, messages::UiAddonNotUi); !fit) {
    return fit;
  }
  std::vector<WantedDocument> wanted;
  for (const auto& [screen, asset] : addon.screens) {
    if (!ui.documents.entries.contains(screen)) {
      return core::fail(core::formatMessage(messages::UiAddonUnknownScreen, addon.id, screen));
    }
    wanted.push_back(WantedDocument{
        .key = screen, .name = std::format("{}.{}", addon.id, screen), .asset = asset});
  }
  const std::string folder = addon.folder + "/";
  ui.rml.trust.allowAddon(folder);
  auto loaded = loadAddonDocuments(ui, addon, wanted);
  if (!loaded) {
    return std::unexpected{loaded.error()};
  }
  DocumentMap fresh;
  for (auto& [screen, document] : *loaded) {
    fresh.emplace(screen, std::move(document));
  }
  switchUi(ui, addon.id, folder, std::move(fresh));
  core::logInfo("{}", core::formatMessage(messages::UiAddonOn, addon.id));
  return {};
}

void useDefaultUi(UiCore& ui) {
  if (ui.addons.id.empty()) {
    return;
  }
  switchUi(ui, {}, {}, {});
}

core::Result<void> addUiPlugin(UiCore& ui, const UiAddon& addon) {
  if (auto fit = checkAddon(addon, UiAddonType::Plugin, messages::UiAddonNotPlugin); !fit) {
    return fit;
  }
  if (std::ranges::contains(ui.addons.plugins, addon.id, &UiPlugin::id)) {
    return core::fail(core::formatMessage(messages::UiPluginAlreadyOn, addon.id));
  }
  const std::string folder = addon.folder + "/";
  ui.rml.trust.allowAddon(folder);
  std::vector<WantedDocument> wanted;
  for (const assets::AssetId& asset : addon.documents) {
    std::string name = pluginDocumentName(addon, asset);
    wanted.push_back(WantedDocument{.key = name, .name = name, .asset = asset});
  }
  auto loaded = loadAddonDocuments(ui, addon, wanted);
  if (!loaded) {
    return std::unexpected{loaded.error()};
  }
  UiPlugin plugin{.id = addon.id, .folder = folder, .documents = {}};
  for (auto& [name, document] : *loaded) {
    ui.documents.entries.insert_or_assign(name, std::move(document));
    plugin.documents.push_back(std::move(name));
  }
  ui.addons.plugins.push_back(std::move(plugin));
  ui.markers.markStale();
  // Over whichever UI is on, without the focus: the screens keep the keyboard and the pad.
  for (const std::string& name : ui.addons.plugins.back().documents) {
    Document& document = *ui.documents.find(name);
    document.element->Show(Rml::ModalFlag::None, Rml::FocusFlag::None);
    document.element->callHandler("on_show", UiArguments{});
  }
  core::logInfo("{}", core::formatMessage(messages::UiPluginOn, addon.id));
  return {};
}

void removeUiPlugins(UiCore& ui) {
  for (const UiPlugin& plugin : ui.addons.plugins) {
    for (const std::string& name : plugin.documents) {
      ui.documents.hide(name);
      if (Document* document = ui.documents.find(name)) {
        ui.rml.context->UnloadDocument(document->element);
        ui.documents.entries.erase(name);
      }
    }
  }
  ui.addons.plugins.clear();
  allowAddonCode(ui);
  ui.markers.markStale();
}

} // namespace dwe::ui
