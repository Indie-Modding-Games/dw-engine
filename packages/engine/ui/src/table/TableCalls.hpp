#pragma once

#include <DweUiBackend.hpp>
#include <UiAnswerDesk.hpp>
#include <UiBackend.hpp>
#include <UiContractCrossing.hpp>
#include <UiContractScreens.hpp>
#include <UiContractStore.hpp>

#include <dwe_ui_documents.h>

#include <algorithm>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "table/TableInput.hpp"

namespace dwe::ui {

// What every group of TableBackend's calls reaches: the backend's table, the host's contract store
// and the backend's documents extension when it has one. A backend from a library keeps the library
// open until the instance is gone.
struct TableLink {
  std::shared_ptr<void> library;
  ui_backend::Instance instance;
  ContractStore* store;
  const ContractScreens* contractScreens;
  ContractCrossing* crossing;
  AnswerDesk* answers;
  const dwe_ui_host* host;
  const dwe_ui_documents_api* docs = nullptr;
  // What the UI pack named to get this backend; empty for the game's own choice.
  std::string choice{};
  TableInput input{};

  [[nodiscard]] const dwe_ui_backend_api& api() const { return instance.api(); }
  [[nodiscard]] const dwe_ui_frame_api& frame() const { return instance.frame(); }
  [[nodiscard]] const dwe_ui_screen_api& screens() const { return instance.screens(); }
  [[nodiscard]] dwe_ui_backend* backend() const { return instance.get(); }
};

class TableLook;

class TableFrame final : public FrameCalls {
public:
  // `look` hears of a new window size; a backend of documents hears of it as an event instead.
  explicit TableFrame(TableLink& link, TableLook* look = nullptr) : link_{&link}, look_{look} {}
  bool handleEvent(const UiEvent& event) override;
  void tick(double seconds) override;
  void update() override;
  [[nodiscard]] UiDrawList drawList() const override;
  [[nodiscard]] bool capturesInput() const override;
  [[nodiscard]] bool hasModal() const override;
  void setDirectionsFree(bool free) override;
  [[nodiscard]] std::vector<std::string> promptActions() const override;
  [[nodiscard]] std::optional<ScreenArea> editingField() const override;
  [[nodiscard]] std::vector<UiCommand> takeCommands() override;
  [[nodiscard]] UiValue reported(std::string_view name) const override;
  [[nodiscard]] std::vector<UiCue> takeCues() override;
  void setSetting(std::string_view name, UiValue value) override;
  [[nodiscard]] UiValue setting(std::string_view name) const override;
  std::size_t fireEvent(std::string_view event, const UiArguments& table) override;

private:
  // Hands a backend of documents a setting the contract does not name; warns once without one.
  void forwardNamed(std::string_view name, const UiValue& value);

  TableLink* link_;
  TableLook* look_;
  std::set<std::string, std::less<>> unseen_;
};

class TableScreens final : public ScreenCalls {
public:
  explicit TableScreens(TableLink& link) : link_{&link} {}
  [[nodiscard]] bool takesDocuments() const override { return false; }
  core::Result<void> loadDocument(std::string_view /*name*/,
                                  const assets::AssetId& /*document*/) override {
    return {};
  }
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
  // The screen's index; warns once about one the contract does not name.
  [[nodiscard]] std::optional<std::uint32_t> known(std::string_view screen);

  TableLink* link_;
  std::map<std::string, std::string, std::less<>> documents_;
  std::set<std::string, std::less<>> unseen_;
};

class TableLook final : public LookCalls {
public:
  TableLook(TableLink& link, int width, int height, float scale);
  void resize(int width, int height) override;
  void setScale(float scale) override;
  [[nodiscard]] float scale() const override { return look_.scale; }
  [[nodiscard]] float dpRatio() const override;
  void setTextFont(TextFont font) override;
  [[nodiscard]] TextFont textFont() const override { return font_; }
  [[nodiscard]] bool fontsDraw(std::string_view /*text*/) const override { return true; }
  [[nodiscard]] std::string_view language() const override;
  void refreshTexts() override { push(); }
  [[nodiscard]] std::vector<std::string> offeredSkins() const override;
  core::Result<void> setSkin(std::string_view id) override;
  [[nodiscard]] std::string_view skin() const override { return look_.skin; }
  [[nodiscard]] std::vector<std::string> checkSkinDocuments() const override { return {}; }
  void setSmoothPictures(bool smooth) override;

private:
  void push();

  TableLink* link_;
  dwe_ui_look look_;
  TextFont font_{};
};

class TableHud final : public HudFeedCalls {
public:
  explicit TableHud(TableLink& link) : link_{&link} {}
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
  void pushSplit();

  TableLink* link_;
  bool split_ = false;
  std::uint32_t home_ = 0;
  bool fan_ = false;
};

class TableAddons final : public AddonCalls {
public:
  explicit TableAddons(TableLink& link) : link_{&link} {}
  core::Result<void> useUiAddon(const UiAddon& addon) override;
  void useDefaultUi() override;
  [[nodiscard]] std::string_view uiAddon() const override { return addon_; }
  [[nodiscard]] std::size_t uiAddonFailures() const override { return 0; }
  core::Result<void> addUiPlugin(const UiAddon& plugin) override;
  void removeUiPlugins() override {}
  [[nodiscard]] std::vector<std::string> uiPlugins() const override { return {}; }
  void setAddonCommandFilter(std::function<bool(std::string_view)> filter) override;

private:
  TableLink* link_;
  std::string addon_;
};

// The element queries reach the backend's dev table when it has one; without, nothing is found.
class TableInspection final : public InspectionCalls {
public:
  explicit TableInspection(TableLink& link) : link_{&link} {}
  [[nodiscard]] std::string focusedElementId(std::string_view /*document*/) const override {
    return {};
  }
  [[nodiscard]] std::string styleProperty(std::string_view /*document*/,
                                          std::string_view /*elementId*/,
                                          std::string_view /*property*/) const override {
    return {};
  }
  [[nodiscard]] std::string elementText(std::string_view document,
                                        std::string_view elementId) const override;
  [[nodiscard]] bool elementHasClass(std::string_view /*document*/, std::string_view /*elementId*/,
                                     std::string_view /*className*/) const override {
    return false;
  }
  [[nodiscard]] std::optional<UiInspection::Point>
  elementCenter(std::string_view document, std::string_view elementId) const override;
  [[nodiscard]] bool elementShown(std::string_view document,
                                  std::string_view elementId) const override;
  [[nodiscard]] std::vector<UiInspection::TextOverflow> overflowingTexts() const override {
    return {};
  }
  [[nodiscard]] std::optional<UiInspection::Rect>
  elementRect(std::string_view document, std::string_view elementId) const override;
  [[nodiscard]] std::optional<UiInspection::Rect>
  elementDrawnRect(std::string_view document, std::string_view elementId) const override;
  [[nodiscard]] std::vector<UiInspection::Rect>
  drawnRects(std::string_view exceptDocument) const override;
  [[nodiscard]] std::vector<UiInspection::Rect>
  drawnRectsIn(std::string_view /*document*/) const override {
    return {};
  }
  [[nodiscard]] std::vector<UiInspection::Rect>
  drawnRectsOf(std::string_view /*document*/, std::string_view /*elementId*/) const override {
    return {};
  }
  [[nodiscard]] std::vector<UiInspection::Rect>
  drawnRectsAround(std::string_view /*document*/, std::string_view /*elementId*/) const override {
    return {};
  }

private:
  TableLink* link_;
};

// The groups of calls over one link, which they all point at, so it does not move.
struct TableFacets {
  TableFacets(TableLink tableLink, int width, int height, float scale)
      : link{std::move(tableLink)}, frame{link, &look}, screens{link},
        look{link, width, height, scale}, hud{link}, addons{link}, inspection{link} {}

  TableLink link;
  TableFrame frame;
  TableScreens screens;
  TableLook look;
  TableHud hud;
  TableAddons addons;
  TableInspection inspection;
};

// ui::Backend over a backend's C table: the groups of calls that Facets holds.
template <class Facets>
class FacetsBackend final : public Backend {
public:
  template <class... Args>
  explicit FacetsBackend(TableLink link, Args... args) : facets_{std::move(link), args...} {}

  [[nodiscard]] FrameCalls& frame() override { return facets_.frame; }
  [[nodiscard]] ScreenCalls& screens() override { return facets_.screens; }
  [[nodiscard]] LookCalls& look() override { return facets_.look; }
  [[nodiscard]] HudFeedCalls& hudFeed() override { return facets_.hud; }
  [[nodiscard]] AddonCalls& addons() override { return facets_.addons; }
  [[nodiscard]] InspectionCalls& inspection() override { return facets_.inspection; }
  [[nodiscard]] const TableLink& link() const { return facets_.link; }

private:
  Facets facets_;
};

using TableBackend = FacetsBackend<TableFacets>;

// The markers a HUD feed is given, each made by `markerOf`, handed to `send` as the C calls take
// them.
template <class MarkerOf, class Send>
void sendMarkers(MarkerOf markerOf, const MinimapMarker& player,
                 const std::optional<MinimapMarker>& partner,
                 std::span<const MinimapMarker> enemies, std::span<const MinimapMarker> items,
                 Send send) {
  const auto listOf = [&](std::span<const MinimapMarker> markers) {
    std::vector<std::invoke_result_t<MarkerOf, const MinimapMarker&>> made;
    made.reserve(markers.size());
    std::ranges::transform(markers, std::back_inserter(made), markerOf);
    return made;
  };
  const auto playerMarker = markerOf(player);
  const auto partnerMarker = partner.transform(markerOf);
  const auto enemyMarkers = listOf(enemies);
  const auto itemMarkers = listOf(items);
  send(&playerMarker, partnerMarker ? &*partnerMarker : nullptr, enemyMarkers.data(),
       static_cast<std::uint32_t>(enemyMarkers.size()), itemMarkers.data(),
       static_cast<std::uint32_t>(itemMarkers.size()));
}

// The map's picture as the C calls take it, borrowing its pixels.
[[nodiscard]] inline dwe_ui_minimap_picture pictureOf(const MinimapPicture& picture) {
  dwe_ui_minimap_picture made{
      .size = sizeof(dwe_ui_minimap_picture),
      .width = picture.image.width,
      .height = picture.image.height,
      .rgba = reinterpret_cast<const std::uint8_t*>(picture.image.pixels.data()),
      .from_grid = {}};
  std::ranges::copy(picture.fromGrid, std::begin(made.from_grid));
  return made;
}

[[nodiscard]] inline std::vector<dwe_ui_minimap_mark> marksOf(std::span<const MinimapMark> marks) {
  std::vector<dwe_ui_minimap_mark> made;
  made.reserve(marks.size());
  for (const MinimapMark& mark : marks) {
    made.push_back({.x = mark.x,
                    .z = mark.z,
                    .kind = static_cast<std::uint32_t>(mark.kind),
                    .pinned = mark.pinned ? 1U : 0U});
  }
  return made;
}

// An image as the C calls take it, borrowing its pixels.
[[nodiscard]] inline dwe_ui_image imageOf(const assets::Image& image) {
  return {.size = sizeof(dwe_ui_image),
          .width = image.width,
          .height = image.height,
          .rgba = reinterpret_cast<const std::uint8_t*>(image.pixels.data()),
          .drawn_width = image.width,
          .drawn_height = image.height};
}

} // namespace dwe::ui
