#include <RmlUi/Core/Context.h>

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "RmlUiCalls.hpp"
#include "UiCore.hpp"
#include "document/SkinSwitch.hpp"
#include "safe_area/SafeAreaLayout.hpp"

namespace dwe::ui {

namespace {

bool moveOutOfCutOuts(UiCore& ui) {
  const SafeAreaInsets insets = safeAreaOf(ui.settings);
  bool moved = false;
  for (auto& [name, document] : ui.documents.entries) {
    if (document.element != nullptr && document.element->IsVisible()) {
      const bool modal = std::ranges::contains(ui.documents.modalStack, name);
      moved |= keepInSafeArea(*document.element, insetsFor(*document.element, modal, insets),
                              document.safeArea);
    }
  }
  return moved;
}

// A screen drawn for the whole window keeps its size while it shows, whatever the menus take.
void fitShownScreens(UiCore& ui) {
  UiFit fit = menuFit();
  ui.documents.forEachVisible([&fit](const Document& document) {
    if (document.element->GetAttribute<Rml::String>(FitAttribute, "") == WindowFit) {
      fit = UiFit::Design;
    }
  });
  if (fit != ui.layout.fit) {
    ui.layout.fit = fit;
    applySize(ui, ui.desc.width, ui.desc.height);
  }
}

} // namespace

bool RmlUiFrame::handleEvent(const UiEvent& event) {
  Rml::Context& context = *core_.rml.context;
  if (const auto* moved = std::get_if<PointerMoved>(&event)) {
    return core_.pointer.moved(*moved, context, core_.documents);
  }
  if (std::holds_alternative<InputFocusLost>(event)) {
    core_.pointer.focusLost(context);
    return false;
  }
  if (const auto* button = std::get_if<PointerButtonChanged>(&event)) {
    return core_.pointer.buttonChanged(*button, context, core_.documents, core_.menu.pendingSteps);
  }
  if (const auto* wheel = std::get_if<WheelMoved>(&event)) {
    return core_.pointer.wheel(*wheel, context, core_.documents);
  }
  if (const auto* resized = std::get_if<ViewResized>(&event)) {
    applySize(core_, resized->width, resized->height);
    core_.pointer.forget();
  }
  return false;
}

void RmlUiFrame::tick(double seconds) {
  // Defensive cleanup: drop any modal-stack entries whose documents are no longer visible, so a
  // stale modal never keeps capturesInput() true.
  Documents& documents = core_.documents;
  std::erase_if(documents.modalStack, [&documents](const std::string& name) {
    const Document* document = documents.find(name);
    return document == nullptr || !document->element->IsVisible();
  });
  core_.pointer.tick(seconds);
  core_.menu.tick(core_.host.input, seconds, *core_.rml.context, documents, core_.queue);
}

void RmlUiFrame::update() {
  fitShownScreens(core_);
  warmOne(core_);
  const int windowWidth = core_.rml.context->GetDimensions().x;
  const std::vector<std::string>& modals = core_.documents.modalStack;
  for (auto& [name, document] : core_.documents.entries) {
    if (document.element != nullptr) {
      const bool modal = std::ranges::find(modals, name) != modals.end();
      core_.layout.split.apply(*document.element, name, modal, windowWidth, document.placement);
    }
  }
  core_.rml.context->Update();
  if (moveOutOfCutOuts(core_)) {
    core_.rml.context->Update();
  }
  if (core_.layout.wholeWords.fit(core_.rml.context->GetDensityIndependentPixelRatio())) {
    core_.rml.context->Update();
  }
  core_.rml.render.beginFrame();
  core_.rml.context->Render();
  ++core_.rml.framesDrawn;
}

UiDrawList RmlUiFrame::drawList() const {
  return core_.rml.render.drawList();
}

bool RmlUiFrame::capturesInput() const {
  return !core_.documents.modalStack.empty() || core_.menu.capturedThisTick;
}

bool RmlUiFrame::hasModal() const {
  return !core_.documents.modalStack.empty();
}

void RmlUiFrame::setDirectionsFree(bool free) {
  core_.menu.directionsFree = free;
}

std::vector<UiCommand> RmlUiFrame::takeCommands() {
  return core_.queue.takeCommands();
}

UiValue RmlUiFrame::reported(std::string_view name) const {
  return core_.queue.reported(name);
}

std::vector<UiCue> RmlUiFrame::takeCues() {
  return core_.queue.takeCues();
}

void RmlUiFrame::setSetting(std::string_view name, UiValue value) {
  core_.settings.set(name, std::move(value), core_.documents);
}

UiValue RmlUiFrame::setting(std::string_view name) const {
  return core_.settings.value(name);
}

std::size_t RmlUiFrame::fireEvent(std::string_view event, const UiArguments& table) {
  return core_.documents.fireEvent(event, table);
}

} // namespace dwe::ui
