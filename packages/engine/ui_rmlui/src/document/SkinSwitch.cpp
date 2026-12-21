#include "document/SkinSwitch.hpp"

#include <UiHostTypes.hpp>

#include <RmlUi/Core/RenderManager.h>

#include <map>
#include <span>
#include <utility>

#include "BackendMessages.hpp"
#include "UiCore.hpp"
#include "document/DocumentLoader.hpp"

namespace dwe::ui {
namespace {

// Loads, hidden, every document the current skin lays out with another document than the one it
// shows. Every document is tried; if any cannot load, the others are unloaded and the errors are
// joined.
Result<DocumentMap> loadReplacements(UiCore& ui) {
  DocumentMap fresh;
  std::string errors;
  for (const auto& [name, document] : ui.documents.entries) {
    if (ui.look.styler.documentOf(name, document.screenAsset) == document.asset) {
      continue;
    }
    auto loaded = loadDetached(ui, name, document.screenAsset);
    if (!loaded) {
      errors += (errors.empty() ? "" : "; ") +
                formatMessage(messages::DocumentReloadFailed, name, loaded.error().message);
      continue;
    }
    fresh.emplace(name, std::move(*loaded));
  }
  if (!errors.empty()) {
    for (const auto& [name, document] : fresh) {
      ui.rml.context->UnloadDocument(document.element);
    }
    return fail(std::move(errors));
  }
  return fresh;
}

} // namespace

std::string_view skinIdOf(const Skin* skin) {
  return skin != nullptr ? skin->id : std::string_view{};
}

Result<void> setSkin(UiCore& ui, std::string_view id) {
  const Skin* skin = ui.look.skins.find(id);
  if (skin == nullptr) {
    return fail(formatMessage(messages::UnknownSkin, id));
  }
  const Skin* previous = ui.look.styler.skin();
  if (skin == previous) {
    return {};
  }
  ui.look.styler.use(skin);
  clearRmlCaches();
  auto fresh = loadReplacements(ui);
  if (!fresh) {
    ui.look.styler.use(previous);
    clearRmlCaches();
    return fail(
        formatMessage(messages::SkinSwitchFailed, id, fresh.error().message, skinIdOf(previous)));
  }
  for (auto& [name, document] : ui.documents.entries) {
    if (!fresh->contains(name)) {
      applySkin(ui, document);
    }
  }
  for (auto& [name, document] : *fresh) {
    swapIn(ui, name, std::move(document));
  }
  ui.look.warming = ui.look.styler.spriteImages();
  ui.host.log.info("{}", formatMessage(messages::SkinChanged, id));
  // Before the game loads its documents (the skin set at start) there is nothing to check yet.
  if (!ui.documents.entries.empty()) {
    static_cast<void>(checkSkinDocuments(ui));
  }
  applyCursor(ui);
  return {};
}

void setSmoothPictures(UiCore& ui, bool smooth) {
  if (!ui.look.styler.setSmoothPictures(smooth)) {
    return;
  }
  clearRmlCaches();
  for (auto& [name, document] : ui.documents.entries) {
    applySkin(ui, document);
  }
  ui.look.warming = ui.look.styler.spriteImages();
}

std::vector<std::string> checkSkinDocuments(const UiCore& ui) {
  return ui.look.styler.unknownClassedDocuments(ui.documents.names());
}

void applyCursor(UiCore& ui) {
  const HostGfx& gfx = ui.host.gfx;
  if (!gfx.takesCursor()) {
    return;
  }
  const Skin* skin = ui.look.styler.skin();
  const std::optional<SkinCursor> cursor =
      skin != nullptr ? ui.look.skins.cursorOf(*skin) : std::nullopt;
  if (!cursor) {
    gfx.setCursor(std::nullopt);
    return;
  }
  auto bytes = ui.host.files.read(cursor->image);
  if (!bytes) {
    ui.host.log.warning("skin cursor {}: {}", cursor->image.str(), bytes.error().message);
    gfx.setCursor(std::nullopt);
    return;
  }
  auto image = decodePng(std::span<const std::byte>{*bytes});
  if (!image) {
    ui.host.log.warning("skin cursor {}: {}", cursor->image.str(), image.error().message);
    gfx.setCursor(std::nullopt);
    return;
  }
  gfx.setCursor(UiCursor{.image = std::move(*image), .hotX = cursor->hotX, .hotY = cursor->hotY});
}

void warmOne(UiCore& ui) {
  std::vector<std::string>& warming = ui.look.warming;
  if (warming.empty()) {
    return;
  }
  const std::string source = std::move(warming.back());
  warming.pop_back();
  // The game hands over a runtime image (a portrait) itself: there is nothing to load ahead.
  if (source.starts_with("runtime/")) {
    return;
  }
  static_cast<void>(ui.rml.context->GetRenderManager().LoadTexture(source).GetDimensions());
}

} // namespace dwe::ui
