#pragma once

#include <DweUiBackend.hpp>
#include <UiBackend.hpp>
#include <UiContractStore.hpp>

#include <map>
#include <string>

namespace dwe::ui {

// What every group of TableBackend's calls reaches: the backend's table and the host's contract
// store.
struct TableLink {
  ui_backend::Instance instance;
  ContractStore* store;
  const dwe_ui_host* host;

  [[nodiscard]] const dwe_ui_backend_api& api() const { return instance.api(); }
  [[nodiscard]] const dwe_ui_frame_api& frame() const { return instance.frame(); }
  [[nodiscard]] const dwe_ui_screen_api& screens() const { return instance.screens(); }
  [[nodiscard]] dwe_ui_backend* backend() const { return instance.get(); }
};

class TableFrame final : public FrameCalls {
public:
  explicit TableFrame(TableLink& link) : link_{&link} {}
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
  TableLink* link_;
};

class TableScreens final : public ScreenCalls {
public:
  explicit TableScreens(TableLink& link) : link_{&link} {}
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
  std::map<std::string, std::string, std::less<>> documents_;
};

class TableLook final : public LookCalls {
public:
  TableLook(TableLink& link, int width, int height, float scale);
  void resize(int width, int height) override;
  void setScale(float scale) override;
  [[nodiscard]] float scale() const override { return look_.scale; }
  [[nodiscard]] float dpRatio() const override { return look_.scale; }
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
      : link{std::move(tableLink)}, frame{link}, screens{link}, look{link, width, height, scale},
        hud{link}, addons{link}, inspection{link} {}

  TableLink link;
  TableFrame frame;
  TableScreens screens;
  TableLook look;
  TableHud hud;
  TableAddons addons;
  TableInspection inspection;
};

// ui::Backend over a backend's C table.
class TableBackend final : public Backend {
public:
  TableBackend(TableLink link, int width, int height, float scale)
      : facets_{std::move(link), width, height, scale} {}

  [[nodiscard]] FrameCalls& frame() override { return facets_.frame; }
  [[nodiscard]] ScreenCalls& screens() override { return facets_.screens; }
  [[nodiscard]] LookCalls& look() override { return facets_.look; }
  [[nodiscard]] HudFeedCalls& hudFeed() override { return facets_.hud; }
  [[nodiscard]] AddonCalls& addons() override { return facets_.addons; }
  [[nodiscard]] InspectionCalls& inspection() override { return facets_.inspection; }

private:
  TableFacets facets_;
};

} // namespace dwe::ui
