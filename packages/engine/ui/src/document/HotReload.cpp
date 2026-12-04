#include "document/HotReload.hpp"

#include <dwe/core/log.hpp>
#include <dwe/core/message.hpp>

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "UiCore.hpp"
#include "document/DocumentLoader.hpp"
#include "messages.hpp"

namespace dwe::ui {
namespace {

// How often hot reload looks at the files, in seconds.
constexpr double ReloadInterval = 0.5;

// Reads the skin catalog again when a skin.yaml or ui/ui_skin.yaml changed, and loads every
// document again in the current skin as the new catalog has it. A catalog that no longer offers the
// current skin (a broken edit) is not taken: the old one stays until the next edit. True when the
// catalog was read again.
bool reloadSkins(UiCore& ui) {
  SkinState& look = ui.look;
  const std::size_t fingerprint = SkinCatalog::sourceFingerprint(*ui.desc.files);
  if (fingerprint == look.sources) {
    return false;
  }
  look.sources = fingerprint;
  const std::string current{skinIdOf(look.styler.skin())};
  SkinCatalog fresh = SkinCatalog::load(*ui.desc.files);
  if (!current.empty() && fresh.find(current) == nullptr) {
    core::logError("{}", core::formatMessage(messages::SkinReloadLostSkin, current));
    return true;
  }
  look.skins = std::move(fresh);
  look.styler.use(current.empty() ? nullptr : look.skins.find(current));
  clearRmlCaches();
  look.styler.forget();
  for (const std::string& name : ui.documents.names()) {
    if (auto swapped = reloadDocument(ui, name); !swapped) {
      core::logError("ui: {}", swapped.error().message);
    }
  }
  look.warming = look.styler.spriteImages();
  core::logInfo("{}", core::formatMessage(messages::SkinsReloaded, look.skins.skins().size()));
  return true;
}

std::vector<std::string> changedDocuments(const UiCore& ui) {
  std::vector<std::string> stale;
  for (const auto& [name, document] : ui.documents.entries) {
    const bool changed = std::ranges::any_of(document.files, [&](const auto& file) {
      return ui.rml.files.fingerprint(file.first) != std::optional<std::size_t>{file.second};
    });
    if (changed) {
      stale.push_back(name);
    }
  }
  return stale;
}

// Waits for the next edit of a document that failed to load instead of failing again every check.
void acceptFiles(UiCore& ui, const std::string& name) {
  for (auto& [path, fingerprint] : ui.documents.find(name)->files) {
    fingerprint = ui.rml.files.fingerprint(path).value_or(0);
  }
}

} // namespace

void reloadChanged(UiCore& ui) {
  if (!ui.desc.hotReload) {
    return;
  }
  const double now = ui.rml.system.GetElapsedTime();
  if (now - ui.look.lastReloadCheck < ReloadInterval) {
    return;
  }
  ui.look.lastReloadCheck = now;
  if (reloadSkins(ui)) {
    return;
  }
  const std::vector<std::string> stale = changedDocuments(ui);
  if (stale.empty()) {
    return;
  }
  clearRmlCaches();
  ui.look.styler.forget();
  for (const std::string& name : stale) {
    if (auto swapped = reloadDocument(ui, name); !swapped) {
      core::logError("ui: {}", swapped.error().message);
      acceptFiles(ui, name);
    }
  }
}

} // namespace dwe::ui
