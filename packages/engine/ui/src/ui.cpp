#include <dwe/core/log.hpp>
#include <dwe/ui/ui.hpp>

#include <RmlUi/Core/Core.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "UiCore.hpp"
#include "addons/UiAddons.hpp"
#include "document/DocumentLoader.hpp"
#include "document/DpScale.hpp"
#include "document/HotReload.hpp"
#include "document/ScriptBridge.hpp"
#include "document/SkinSwitch.hpp"
#include "scripting.hpp"

namespace dwe::ui {
namespace {

// There may be one Ui at a time, because RmlUi's interfaces and factory are global.
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables): guards RmlUi's global state.
bool uiAlive = false;

} // namespace

std::string valueText(const UiValue& value, std::string_view none) {
  if (const auto* flag = std::get_if<bool>(&value)) {
    return *flag ? "true" : "false";
  }
  if (const auto* number = std::get_if<double>(&value)) {
    return std::format("{}", *number);
  }
  if (const auto* text = std::get_if<std::string>(&value)) {
    return *text;
  }
  return std::string{none};
}

core::Result<std::unique_ptr<Ui>> Ui::create(const UiDesc& desc) {
  if (desc.files == nullptr) {
    return core::fail("the UI needs a file system");
  }
  if (uiAlive) {
    return core::fail("there may be only one UI at a time");
  }
  auto vm = script::ScriptVm::create(desc.scripts);
  if (!vm) {
    return std::unexpected{vm.error()};
  }
  uiAlive = true;
  auto impl = std::make_unique<Impl>(desc, std::move(*vm));
  impl->desc.scale = validScale(desc.scale).value_or(1.0F);
  impl->rml.scripting =
      std::make_unique<Scripting>(*impl->rml.vm, scriptHostOf(*impl), impl->rml.trust);
  if (auto started = startUi(*impl); !started) {
    impl.reset();
    uiAlive = false;
    return std::unexpected{started.error()};
  }
  core::logInfo("RmlUi {} started", Rml::GetVersion());
  return std::unique_ptr<Ui>{new Ui{std::move(impl)}};
}

Ui::Ui(std::unique_ptr<Impl> impl) : impl_{std::move(impl)} {}

Ui::~Ui() {
  impl_.reset();
  uiAlive = false;
}

core::Result<void> Ui::loadDocument(std::string_view name, const assets::AssetId& document) {
  return ui::loadDocument(*impl_, name, document);
}

void Ui::show(std::string_view name, bool modal, const UiArguments& arguments) {
  showScreen(*impl_, name, modal, arguments);
}

void Ui::hide(std::string_view name) {
  impl_->documents.hide(name);
}

bool Ui::isVisible(std::string_view name) const {
  return impl_->documents.isVisible(name);
}

void Ui::mapScreen(std::string_view screen, std::string_view document) {
  if (document.empty() || document == screen) {
    impl_->documents.screens.erase(std::string{screen});
  } else {
    impl_->documents.screens.insert_or_assign(std::string{screen}, std::string{document});
  }
}

void Ui::clearScreenMap() {
  impl_->documents.screens.clear();
}

std::string_view Ui::screenDocument(std::string_view screen) const {
  return impl_->documents.documentOf(screen);
}

void Ui::requestScreen(std::string_view screen, bool modal, const UiArguments& arguments) {
  showScreen(*impl_, screen, modal, arguments);
}

void Ui::closeScreen(std::string_view screen) {
  impl_->documents.hide(screen);
}

bool Ui::isScreenOpen(std::string_view screen) const {
  return impl_->documents.isVisible(screen);
}

core::Result<void> Ui::useUiAddon(const UiAddon& addon) {
  return ui::useUiAddon(*impl_, addon);
}

void Ui::useDefaultUi() {
  ui::useDefaultUi(*impl_);
}

std::string_view Ui::uiAddon() const {
  return impl_->addons.id;
}

std::size_t Ui::uiAddonFailures() const {
  if (impl_->addons.id.empty()) {
    return 0;
  }
  const std::string documents = impl_->addons.id + ".";
  const std::array<std::string_view, 2> owners{documents, impl_->addons.folder};
  return impl_->rml.scripting->failures(owners);
}

core::Result<void> Ui::addUiPlugin(const UiAddon& plugin) {
  return ui::addUiPlugin(*impl_, plugin);
}

void Ui::removeUiPlugins() {
  ui::removeUiPlugins(*impl_);
}

std::vector<std::string> Ui::uiPlugins() const {
  std::vector<std::string> ids;
  for (const UiPlugin& plugin : impl_->addons.plugins) {
    ids.push_back(plugin.id);
  }
  return ids;
}

void Ui::setAddonCommandFilter(std::function<bool(std::string_view)> filter) {
  impl_->addons.commandFilter = std::move(filter);
}

void Ui::setTextFont(TextFont font) {
  if (font != textFont()) {
    impl_->layout.wholeWords.measureAgain();
  }
  impl_->rml.fonts.setTextFont(font);
}

TextFont Ui::textFont() const {
  return impl_->rml.fonts.textFont();
}

bool Ui::fontsDraw(std::string_view text) const {
  return impl_->rml.fonts.covers(text);
}

std::string_view Ui::language() const {
  const localization::Catalog* texts = impl_->texts.catalog;
  return texts != nullptr ? std::string_view{texts->language()} : std::string_view{};
}

const SkinCatalog& Ui::skins() const {
  return impl_->look.skins;
}

core::Result<void> Ui::setSkin(std::string_view id) {
  if (id != skin()) {
    impl_->layout.wholeWords.measureAgain();
  }
  return ui::setSkin(*impl_, id);
}

void Ui::setSmoothPictures(bool smooth) {
  ui::setSmoothPictures(*impl_, smooth);
}

void Ui::setUpscaleCache(std::shared_ptr<const render::UpscaleCache> cache) {
  impl_->rml.render.setUpscaleCache(std::move(cache));
}

std::vector<std::string> Ui::checkSkinDocuments() const {
  return ui::checkSkinDocuments(*impl_);
}

std::string_view Ui::skin() const {
  return skinIdOf(impl_->look.styler.skin());
}

void Ui::setMenuDocument(std::string_view name) {
  impl_->menu.menuDocument = name;
}

void Ui::setMenuShut(bool shut) {
  impl_->menu.menuShut = shut;
}

bool Ui::handleEvent(const platform::Event& event) {
  UiCore& ui = *impl_;
  Rml::Context& context = *ui.rml.context;
  if (const auto* moved = std::get_if<platform::MouseMoved>(&event)) {
    return ui.pointer.moved(*moved, context, ui.documents);
  }
  if (std::holds_alternative<platform::FocusLost>(event)) {
    ui.pointer.focusLost(context);
    return false;
  }
  if (const auto* button = std::get_if<platform::MouseButtonChanged>(&event)) {
    return ui.pointer.buttonChanged(*button, context, ui.documents, ui.menu.pendingSteps);
  }
  if (const auto* wheel = std::get_if<platform::MouseWheelMoved>(&event)) {
    return ui.pointer.wheel(*wheel, context, ui.documents);
  }
  if (const auto* resized = std::get_if<platform::WindowResized>(&event)) {
    applySize(ui, resized->width, resized->height);
    ui.pointer.forget();
  }
  return false;
}

void Ui::tick(const input::InputState& input, double seconds) {
  // Defensive cleanup: drop any modal-stack entries whose documents are no longer visible, so a
  // stale modal never keeps capturesInput() true.
  Documents& documents = impl_->documents;
  std::erase_if(documents.modalStack, [&documents](const std::string& name) {
    const Document* document = documents.find(name);
    return document == nullptr || !document->element->IsVisible();
  });
  impl_->pointer.tick(seconds);
  impl_->menu.tick(input, seconds, *impl_->rml.context, documents, impl_->queue);
}

bool Ui::capturesInput() const {
  return !impl_->documents.modalStack.empty() || impl_->menu.capturedThisTick;
}

bool Ui::hasModal() const {
  return !impl_->documents.modalStack.empty();
}

std::vector<UiCommand> Ui::takeCommands() {
  return impl_->queue.takeCommands();
}

UiValue Ui::reported(std::string_view name) const {
  return impl_->queue.reported(name);
}

std::vector<UiCue> Ui::takeCues() {
  return impl_->queue.takeCues();
}

std::size_t Ui::fireEvent(std::string_view event, const UiArguments& table) {
  return impl_->documents.fireEvent(event, table);
}

void Ui::setSetting(std::string_view name, UiValue value) {
  impl_->settings.set(name, std::move(value), impl_->documents);
}

UiValue Ui::setting(std::string_view name) const {
  return impl_->settings.value(name);
}

void Ui::resize(int width, int height) {
  applySize(*impl_, width, height);
}

void Ui::setScale(float scale) {
  const std::optional<float> valid = validScale(scale);
  if (!valid) {
    core::logWarning("ui: ignored a UI scale that is not a number");
    return;
  }
  impl_->desc.scale = *valid;
  applySize(*impl_, impl_->desc.width, impl_->desc.height);
}

float Ui::scale() const {
  return impl_->desc.scale;
}

float Ui::dpRatio() const {
  return impl_->rml.context->GetDensityIndependentPixelRatio();
}

void Ui::setMinimap(const MinimapGrid& grid, std::string_view mapNameKey) {
  UiCore& ui = *impl_;
  ui.minimap.show(grid, mapNameKey, ui.rml.sources);
  for (auto& [name, document] : ui.documents.entries) {
    ui.minimap.showName(*document.element, *ui.texts.catalog, ui.layout.wholeWords);
  }
  ui.markers.forgetShown();
}

std::string Ui::setGeneratedImage(std::string_view name, assets::Image image) {
  return impl_->rml.setGeneratedImage(name, std::move(image));
}

void Ui::refreshTexts() {
  UiCore& ui = *impl_;
  const localization::Catalog& texts = *ui.texts.catalog;
  if (ui.rml.fonts.setLanguage(texts.language())) {
    Rml::ReleaseFontResources();
  }
  for (auto& [name, document] : ui.documents.entries) {
    applyLanguage(*document.element, texts);
    ui.minimap.showName(*document.element, texts, ui.layout.wholeWords);
  }
  ui.documents.forEachVisible(
      [](Document& document) { document.element->callHandler(LanguageHandler); });
}

void Ui::setMinimapMarkers(const MinimapMarker& player, const std::optional<MinimapMarker>& partner,
                           std::span<const MinimapMarker> enemies,
                           std::span<const MinimapMarker> items) {
  impl_->markers.place(impl_->documents.entries, impl_->minimap, player, partner, enemies, items);
}

void Ui::setSplit(const ScreenSplit& split) {
  impl_->layout.split.setSplit(split);
}

void Ui::setPanelHome(std::string_view name) {
  impl_->layout.split.setPanelHome(name);
}

void Ui::setTouchFan(bool open) {
  impl_->layout.split.setTouchFan(open);
}

void Ui::setDirectionsFree(bool free) {
  impl_->menu.directionsFree = free;
}

void Ui::update() {
  UiCore& ui = *impl_;
  warmOne(ui);
  const int windowWidth = ui.rml.context->GetDimensions().x;
  for (auto& [name, document] : ui.documents.entries) {
    if (document.element != nullptr) {
      const bool modal =
          std::ranges::find(ui.documents.modalStack, name) != ui.documents.modalStack.end();
      ui.layout.split.apply(*document.element, name, modal, windowWidth, document.placement);
    }
  }
  ui.rml.context->Update();
  if (ui.layout.wholeWords.fit(ui.rml.context->GetDensityIndependentPixelRatio())) {
    ui.rml.context->Update();
  }
  ui.rml.render.beginFrame();
  ui.rml.context->Render();
}

void Ui::reloadChanged() {
  ui::reloadChanged(*impl_);
}

core::Result<void> Ui::callScript(std::string_view document, std::string_view function,
                                  std::span<const std::string> arguments) {
  Document* found = impl_->documents.findScreen(document);
  if (found == nullptr) {
    return core::fail(std::format("no document named {}", document));
  }
  const LuaCallee callee{
      .function = nullptr, .environment = &found->element->environment(), .name = function};
  auto result = impl_->rml.scripting->call(callee, arguments);
  if (!result) {
    return std::unexpected{result.error()};
  }
  if (!result->called) {
    return core::fail(std::format("{} has no function {}", document, function));
  }
  return {};
}

} // namespace dwe::ui
