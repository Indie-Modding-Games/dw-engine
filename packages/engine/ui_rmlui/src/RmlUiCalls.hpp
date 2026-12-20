#pragma once

#include <UiBackend.hpp>

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::ui {

struct UiCore;

// The RmlUi + Lua backend's answer to each group of calls of the Ui's facets: each part works on
// the UiCore its RmlUiBackend owns.
class RmlUiFrame final : public FrameCalls {
public:
  using Area = ScreenArea;
  explicit RmlUiFrame(UiCore& core) : core_{core} {}
  bool handleEvent(const platform::Event& event) override;
  void tick(const input::InputState& input, double seconds) override;
  void update() override;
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
  UiCore& core_;
};

class RmlUiScreens final : public ScreenCalls {
public:
  explicit RmlUiScreens(UiCore& core) : core_{core} {}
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
  UiCore& core_;
};

class RmlUiLook final : public LookCalls {
public:
  explicit RmlUiLook(UiCore& core) : core_{core} {}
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
  void setUpscaleCache(std::shared_ptr<const render::UpscaleCache> cache) override;

private:
  UiCore& core_;
};

class RmlUiHudFeed final : public HudFeedCalls {
public:
  explicit RmlUiHudFeed(UiCore& core) : core_{core} {}
  void setMinimap(const MinimapGrid& grid, std::string_view mapNameKey) override;
  void setMinimapMarkers(const MinimapMarker& player, const std::optional<MinimapMarker>& partner,
                         std::span<const MinimapMarker> enemies,
                         std::span<const MinimapMarker> items) override;
  std::string setGeneratedImage(std::string_view name, assets::Image image) override;
  void setSplit(const ScreenSplit& split) override;
  void setPanelHome(std::string_view name) override;
  void setTouchFan(bool open) override;

private:
  UiCore& core_;
};

class RmlUiAddonHost final : public AddonCalls {
public:
  explicit RmlUiAddonHost(UiCore& core) : core_{core} {}
  core::Result<void> useUiAddon(const UiAddon& addon) override;
  void useDefaultUi() override;
  [[nodiscard]] std::string_view uiAddon() const override;
  [[nodiscard]] std::size_t uiAddonFailures() const override;
  core::Result<void> addUiPlugin(const UiAddon& plugin) override;
  void removeUiPlugins() override;
  [[nodiscard]] std::vector<std::string> uiPlugins() const override;
  void setAddonCommandFilter(std::function<bool(std::string_view)> filter) override;

private:
  UiCore& core_;
};

class RmlUiInspection final : public InspectionCalls {
public:
  using Point = UiInspection::Point;
  using Rect = UiInspection::Rect;
  using TextOverflow = UiInspection::TextOverflow;
  explicit RmlUiInspection(UiCore& core) : core_{core} {}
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
  UiCore& core_;
};

} // namespace dwe::ui
