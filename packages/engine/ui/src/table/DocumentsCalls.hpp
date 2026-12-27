#pragma once

#include <dwe_ui_documents.h>

#include <map>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include "table/TableCalls.hpp"

// ui::Backend over a C table whose backend hands out the documents extension
// (dwe_ui_documents.h): screens and documents by name, the look's own calls, the HUD feed with
// exact values, addons and plugins, and the element queries.
namespace dwe::ui {

[[nodiscard]] inline dwe_ui_slice sliceOf(std::string_view text) {
  return {.data = text.data(), .length = static_cast<std::uint32_t>(text.size())};
}

// A text a call of the extension writes: the call answers the bytes it takes, so a text longer
// than the first buffer is asked for once more with room for it.
template <class Call>
[[nodiscard]] std::string textFrom(Call&& call) {
  std::string text(256, '\0');
  const std::uint32_t length = call(text.data(), static_cast<std::uint32_t>(text.size()));
  if (length > text.size()) {
    text.resize(length);
    std::ignore = call(text.data(), length);
  }
  text.resize(length);
  return text;
}

// A list a call of the extension writes, one text per line.
[[nodiscard]] std::vector<std::string> linesOf(std::string_view text);

class DocScreens final : public ScreenCalls {
public:
  explicit DocScreens(TableLink& link) : link_{&link}, calls_{link.docs->screens} {}
  core::Result<void> loadDocument(std::string_view name, const assets::AssetId& document) override;
  void showScreen(std::string_view screen, bool modal, const UiArguments& arguments) override;
  void hideScreen(std::string_view screen) override;
  [[nodiscard]] bool isScreenOpen(std::string_view screen) const override;
  void mapScreen(std::string_view screen, std::string_view document) override;
  void clearScreenMap() override;
  [[nodiscard]] std::string_view screenDocument(std::string_view screen) const override;
  void setMenuDocument(std::string_view name) override;
  void setMenuShut(bool shut) override;
  void reloadChanged() override;
  core::Result<void> callScript(std::string_view document, std::string_view function,
                                std::span<const std::string> arguments) override;

private:
  TableLink* link_;
  const dwe_ui_doc_screens_api* calls_;
  mutable std::map<std::string, std::string, std::less<>> documents_;
};

class DocLook final : public LookCalls {
public:
  explicit DocLook(TableLink& link) : link_{&link}, calls_{link.docs->look} {}
  void resize(int width, int height) override;
  void setScale(float scale) override;
  [[nodiscard]] float scale() const override;
  [[nodiscard]] float dpRatio() const override;
  void setTextFont(TextFont font) override;
  [[nodiscard]] TextFont textFont() const override;
  [[nodiscard]] bool fontsDraw(std::string_view text) const override;
  [[nodiscard]] std::string_view language() const override;
  void refreshTexts() override;
  [[nodiscard]] std::vector<std::string> offeredSkins() const override;
  core::Result<void> setSkin(std::string_view id) override;
  [[nodiscard]] std::string_view skin() const override;
  [[nodiscard]] std::vector<std::string> checkSkinDocuments() const override;
  void setSmoothPictures(bool smooth) override;

private:
  TableLink* link_;
  const dwe_ui_doc_look_api* calls_;
  mutable std::string language_;
  mutable std::string skin_;
};

class DocHud final : public HudFeedCalls {
public:
  explicit DocHud(TableLink& link) : link_{&link}, calls_{link.docs->hud} {}
  void setMinimap(const MinimapGrid& grid, std::string_view mapNameKey) override;
  void setMinimapMarkers(const MinimapMarker& player, const std::optional<MinimapMarker>& partner,
                         std::span<const MinimapMarker> enemies,
                         std::span<const MinimapMarker> items) override;
  void setMinimapMarks(std::span<const MinimapMark> marks) override;
  std::string setGeneratedImage(std::string_view name, assets::Image image) override;
  void setSplit(const ScreenSplit& split) override;
  void setPanelHome(std::string_view name) override;
  void setTouchFan(bool open) override;

private:
  TableLink* link_;
  const dwe_ui_doc_hud_api* calls_;
};

class DocAddons final : public AddonCalls {
public:
  explicit DocAddons(TableLink& link) : link_{&link}, calls_{link.docs->addons} {}
  core::Result<void> useUiAddon(const UiAddon& addon) override;
  void useDefaultUi() override;
  [[nodiscard]] std::string_view uiAddon() const override;
  [[nodiscard]] std::size_t uiAddonFailures() const override;
  core::Result<void> addUiPlugin(const UiAddon& plugin) override;
  void removeUiPlugins() override;
  [[nodiscard]] std::vector<std::string> uiPlugins() const override;
  void setAddonCommandFilter(std::function<bool(std::string_view)> filter) override;

private:
  TableLink* link_;
  const dwe_ui_doc_addons_api* calls_;
  mutable std::string addon_;
};

class DocInspection final : public InspectionCalls {
public:
  explicit DocInspection(TableLink& link) : link_{&link}, calls_{link.docs->inspect} {}
  [[nodiscard]] std::string focusedElementId(std::string_view document) const override;
  [[nodiscard]] std::string styleProperty(std::string_view document, std::string_view elementId,
                                          std::string_view property) const override;
  [[nodiscard]] std::string elementText(std::string_view document,
                                        std::string_view elementId) const override;
  [[nodiscard]] bool elementHasClass(std::string_view document, std::string_view elementId,
                                     std::string_view className) const override;
  [[nodiscard]] std::optional<UiInspection::Point>
  elementCenter(std::string_view document, std::string_view elementId) const override;
  [[nodiscard]] bool elementShown(std::string_view document,
                                  std::string_view elementId) const override;
  [[nodiscard]] std::vector<UiInspection::TextOverflow> overflowingTexts() const override;
  [[nodiscard]] std::optional<UiInspection::Rect>
  elementRect(std::string_view document, std::string_view elementId) const override;
  [[nodiscard]] std::optional<UiInspection::Rect>
  elementDrawnRect(std::string_view document, std::string_view elementId) const override;
  [[nodiscard]] std::vector<UiInspection::Rect>
  drawnRects(std::string_view exceptDocument) const override;
  [[nodiscard]] std::vector<UiInspection::Rect>
  drawnRectsIn(std::string_view document) const override;
  [[nodiscard]] std::vector<UiInspection::Rect>
  drawnRectsOf(std::string_view document, std::string_view elementId) const override;
  [[nodiscard]] std::vector<UiInspection::Rect>
  drawnRectsAround(std::string_view document, std::string_view elementId) const override;

private:
  TableLink* link_;
  const dwe_ui_doc_inspect_api* calls_;
};

struct DocumentsFacets {
  explicit DocumentsFacets(TableLink tableLink)
      : link{std::move(tableLink)}, frame{link}, screens{link}, look{link}, hud{link}, addons{link},
        inspection{link} {}

  TableLink link;
  TableFrame frame;
  DocScreens screens;
  DocLook look;
  DocHud hud;
  DocAddons addons;
  DocInspection inspection;
};

using DocumentsBackend = FacetsBackend<DocumentsFacets>;

// Whether a backend's extension has every group DocumentsBackend calls.
[[nodiscard]] bool documentsComplete(const dwe_ui_documents_api& docs);

} // namespace dwe::ui
