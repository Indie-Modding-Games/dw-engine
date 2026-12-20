#include "input/PointerInput.hpp"

#include <RmlUi/Core/ComputedValues.h>
#include <RmlUi/Core/ElementDocument.h>

#include <algorithm>
#include <cstddef>
#include <optional>
#include <utility>

#include "ui_selectors.hpp"

namespace dwe::ui {
namespace {

// RmlUi's mouse button numbers.
std::optional<int> mouseButtonIndex(platform::MouseButton button) {
  switch (button) {
  case platform::MouseButton::Left:
    return 0;
  case platform::MouseButton::Right:
    return 1;
  case platform::MouseButton::Middle:
    return 2;
  case platform::MouseButton::Back:
  case platform::MouseButton::Forward:
    break;
  }
  return std::nullopt;
}

} // namespace

bool PointerInput::selectable(const Rml::Element* element) {
  return element != nullptr &&
         element->GetComputedValues().tab_index() == Rml::Style::TabIndex::Auto;
}

Rml::Element* PointerInput::entryUnderPointer(Rml::Context& context) {
  for (Rml::Element* element = context.GetHoverElement(); element != nullptr;
       element = element->GetParentNode()) {
    if (selectable(element)) {
      return element;
    }
  }
  return nullptr;
}

bool PointerInput::typingInTopModal(Documents& documents) {
  Document* modal = documents.topModal();
  if (modal == nullptr) {
    return false;
  }
  Rml::ElementList fields;
  modal->element->QuerySelectorAll(fields, Rml::String{EditingFieldSelector});
  return std::ranges::any_of(fields,
                             [](const Rml::Element* field) { return field->IsVisible(true); });
}

bool PointerInput::moved(const platform::MouseMoved& moved, Rml::Context& context,
                         Documents& documents) {
  x_ = moved.x;
  y_ = moved.y;
  const input::touch::DragStep step = touchScroll_.move(moved.x, moved.y);
  if (step == input::touch::DragStep::Started) {
    // The finger left the entry it pressed: no click when it lets go.
    context.ProcessMouseLeave();
    entry_ = {};
  }
  if (step != input::touch::DragStep::None) {
    return true;
  }
  context.ProcessMouseMove(static_cast<int>(moved.x), static_cast<int>(moved.y), 0);
  Rml::Element* entry = entryUnderPointer(context);
  const bool entered = entry != entry_.get();
  entry_ = entry != nullptr ? entry->GetObserverPtr() : Rml::ObserverPtr<Rml::Element>{};
  if (!std::exchange(known_, true)) {
    return true; // nor switch the prompts to the mouse
  }
  if (entered && entry != nullptr && !documents.modalStack.empty() &&
      context.GetFocusElement() != entry && !typingInTopModal(documents)) {
    entry->Focus(true);
  }
  return false;
}

void PointerInput::focusLost(Rml::Context& context) {
  if (std::ranges::any_of(rmlButtonsDown_, [](bool down) { return down; })) {
    context.ProcessMouseLeave();
    for (std::size_t index = 0; index < rmlButtonsDown_.size(); ++index) {
      if (std::exchange(rmlButtonsDown_.at(index), false)) {
        context.ProcessMouseButtonUp(static_cast<int>(index), 0);
      }
    }
  }
  capturedButtons_.fill(false);
  touchScroll_.cancel();
  known_ = false;
}

void PointerInput::release(platform::MouseButton button, Rml::Context& context) {
  if (auto index = mouseButtonIndex(button)) {
    rmlButtonsDown_.at(static_cast<std::size_t>(*index)) = false;
    context.ProcessMouseButtonUp(*index, 0);
  }
}

void PointerInput::press(platform::MouseButton button, Rml::Context& context) {
  auto index = mouseButtonIndex(button);
  if (!index) {
    return;
  }
  Rml::Element* focused = context.GetFocusElement();
  rmlButtonsDown_.at(static_cast<std::size_t>(*index)) = true;
  context.ProcessMouseButtonDown(*index, 0);
  // RmlUi focuses whatever is clicked, such as a menu's background; keep the focus on an entry, so
  // the keyboard and the gamepad go on from it.
  Rml::Element* clicked = context.GetFocusElement();
  if (focused != nullptr && clicked != focused && !selectable(clicked)) {
    focused->Focus();
  }
}

bool PointerInput::buttonChanged(const platform::MouseButtonChanged& button, Rml::Context& context,
                                 const Documents& documents, std::vector<NavCommand>& steps) {
  const auto slot = static_cast<std::size_t>(button.button);
  if (button.button == platform::MouseButton::Left) {
    if (button.down) {
      touchScroll_.press(context, x_, y_);
    } else {
      touchScroll_.release();
    }
  }
  if (!button.down) {
    release(button.button, context);
    return std::exchange(capturedButtons_.at(slot), false);
  }
  if (!documents.modalStack.empty() && button.button == platform::MouseButton::Right) {
    steps.push_back(NavCommand::Cancel);
  }
  press(button.button, context);
  capturedButtons_.at(slot) = !documents.modalStack.empty() || context.IsMouseInteracting();
  return capturedButtons_.at(slot);
}

bool PointerInput::wheel(const platform::MouseWheelMoved& wheel, Rml::Context& context,
                         const Documents& documents) {
  touchScroll_.stopFling();
  // RmlUi scrolls down for positive values; the platform reports turning the wheel away as
  // positive.
  context.ProcessMouseWheel(Rml::Vector2f{wheel.x, -wheel.y}, 0);
  return !documents.modalStack.empty() || context.IsMouseInteracting();
}

} // namespace dwe::ui
