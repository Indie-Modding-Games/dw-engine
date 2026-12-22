#include <CoreLog.hpp>
#include <UiContractValue.hpp>

#include <variant>
#include <vector>

#include "table/DocumentsCalls.hpp"
#include "table/TableCalls.hpp"

namespace dwe::ui {
namespace {

std::int32_t pixels(float value) {
  return static_cast<std::int32_t>(value);
}

float exact(float value) {
  return value;
}

// The pointer half of an event: `convert` makes the C event's numbers, the wheel's steps go to the
// two members given.
template <class Event, class Number>
void setPointer(Event& made, const UiEvent& event, Number (*convert)(float), Number Event::* wheelX,
                Number Event::* wheelY) {
  if (const auto* moved = std::get_if<PointerMoved>(&event)) {
    made.type = DWE_UI_EV_POINTER_MOVE;
    made.x = convert(moved->x);
    made.y = convert(moved->y);
  } else if (const auto* button = std::get_if<PointerButtonChanged>(&event)) {
    made.type = button->down ? DWE_UI_EV_POINTER_DOWN : DWE_UI_EV_POINTER_UP;
    made.button = static_cast<std::uint32_t>(button->button);
  } else if (const auto* wheel = std::get_if<WheelMoved>(&event)) {
    made.type = DWE_UI_EV_WHEEL;
    made.*wheelX = convert(wheel->x);
    made.*wheelY = convert(wheel->y);
  }
}

dwe_ui_event eventOf(const UiEvent& event) {
  dwe_ui_event made{.size = sizeof(dwe_ui_event),
                    .type = DWE_UI_EV_FOCUS_LOST,
                    .x = 0,
                    .y = 0,
                    .dx = 0,
                    .dy = 0,
                    .button = 0,
                    .finger = 0,
                    .text = nullptr,
                    .text_len = 0};
  setPointer(made, event, &pixels, &dwe_ui_event::dx, &dwe_ui_event::dy);
  return made;
}

std::uint32_t deviceOf(const dwe_ui_host& host) {
  return host.input != nullptr ? host.input->device(host.user) : DWE_UI_DEVICE_KEYBOARD_MOUSE;
}

dwe_ui_doc_event docEventOf(const UiEvent& event) {
  dwe_ui_doc_event made{.size = sizeof(dwe_ui_doc_event),
                        .type = DWE_UI_EV_FOCUS_LOST,
                        .x = 0.0F,
                        .y = 0.0F,
                        .button = 0,
                        .width = 0,
                        .height = 0};
  setPointer(made, event, &exact, &dwe_ui_doc_event::x, &dwe_ui_doc_event::y);
  if (const auto* resized = std::get_if<ViewResized>(&event)) {
    made.type = DWE_UI_DOC_EV_RESIZE;
    made.width = resized->width;
    made.height = resized->height;
  }
  return made;
}

double nowOf(const dwe_ui_host& host) {
  return host.now_seconds != nullptr ? host.now_seconds(host.user) : 0.0;
}

} // namespace

bool TableFrame::handleEvent(const UiEvent& event) {
  if (link_->docs != nullptr) {
    const dwe_ui_doc_event made = docEventOf(event);
    return link_->docs->frame->event(link_->backend(), &made) != 0;
  }
  if (link_->frame().event == nullptr || std::holds_alternative<ViewResized>(event)) {
    return false;
  }
  const dwe_ui_event made = eventOf(event);
  return link_->frame().event(link_->backend(), &made) != 0;
}

void TableFrame::tick(double seconds) {
  link_->frame().tick(link_->backend(), nullptr, 0, deviceOf(*link_->host), seconds);
}

void TableFrame::forwardSettings() {
  const std::vector<dwe_ui_key> changed = link_->store->takeChanged();
  if (!changed.empty()) {
    link_->frame().settings_changed(link_->backend(), changed.data(),
                                    static_cast<std::uint32_t>(changed.size()));
  }
}

void TableFrame::update() {
  forwardSettings();
  link_->frame().update(link_->backend(), nowOf(*link_->host));
}

UiDrawList TableFrame::drawList() const {
  dwe_ui_draw_list list{.size = sizeof(dwe_ui_draw_list), .count = 0, .draws = nullptr};
  if (link_->frame().draw_list(link_->backend(), &list) == 0) {
    return {.size = sizeof(dwe_ui_draw_list), .count = 0, .draws = nullptr};
  }
  return list;
}

bool TableFrame::capturesInput() const {
  return link_->frame().captures_input(link_->backend()) != 0;
}

bool TableFrame::hasModal() const {
  return link_->frame().has_modal(link_->backend()) != 0;
}

void TableFrame::setDirectionsFree(bool free) {
  link_->frame().directions_free(link_->backend(), free ? 1 : 0);
}

std::vector<std::string> TableFrame::promptActions() const {
  if (link_->docs == nullptr) {
    return {};
  }
  return linesOf(textFrom([this](char* out, std::uint32_t cap) {
    return link_->docs->frame->prompt_actions(link_->backend(), out, cap);
  }));
}

std::optional<ScreenArea> TableFrame::editingField() const {
  dwe_ui_rect rect{};
  if (link_->frame().editing_field(link_->backend(), &rect) == 0) {
    return std::nullopt;
  }
  return ScreenArea{.x = rect.left,
                    .y = rect.top,
                    .width = rect.right - rect.left,
                    .height = rect.bottom - rect.top};
}

std::vector<UiCommand> TableFrame::takeCommands() {
  return link_->store->outbox().takeCommands();
}

UiValue TableFrame::reported(std::string_view name) const {
  return link_->store->outbox().reported(name);
}

std::vector<UiCue> TableFrame::takeCues() {
  return link_->store->outbox().takeCues();
}

// Each change reaches the backend at once, so the documents see the settings change in the
// order the game changes them.
void TableFrame::setSetting(std::string_view name, UiValue value) {
  switch (link_->store->setSetting(name, value)) {
  case SettingChange::Keyed:
    forwardSettings();
    // Documents fire the events of their scripts themselves.
    if (link_->docs == nullptr) {
      for (const std::string_view event :
           link_->answers->eventsOf({*link_->store, *link_->crossing}, name, value)) {
        fireEvent(event, {{"name", std::string{name}}, {"value", value}});
      }
    }
    break;
  case SettingChange::Named:
    forwardNamed(name, value);
    break;
  case SettingChange::None:
    break;
  }
}

void TableFrame::forwardNamed(std::string_view name, const UiValue& value) {
  if (link_->docs != nullptr) {
    const dwe_ui_named_value setting{.name = sliceOf(name), .value = cValueOf(value)};
    link_->docs->frame->set_setting(link_->backend(), &setting);
  } else if (unseen_.emplace(name).second) {
    core::logWarning("ui: the contract has no setting {}, so the backend does not see it", name);
  }
}

UiValue TableFrame::setting(std::string_view name) const {
  return link_->store->setting(name);
}

std::size_t TableFrame::fireEvent(std::string_view event, const UiArguments& table) {
  if (link_->docs != nullptr) {
    std::vector<dwe_ui_named_value> fields;
    fields.reserve(table.size());
    for (const auto& [name, value] : table) {
      fields.push_back({.name = sliceOf(name), .value = cValueOf(value)});
    }
    return link_->docs->frame->fire_event(link_->backend(), sliceOf(event), fields.data(),
                                          static_cast<std::uint32_t>(fields.size()));
  }
  const std::optional<dwe_ui_key> key = link_->store->keys().key(DWE_UI_K_EVENT, event);
  if (!key) {
    return 0;
  }
  UiArguments versioned = table;
  versioned.insert_or_assign("version", UiEventVersion);
  const std::vector<dwe_ui_field> fields =
      link_->crossing->eventFields(link_->store->keys(), key->entry, versioned);
  return link_->frame().fire_event(link_->backend(), *key, fields.data(),
                                   static_cast<std::uint32_t>(fields.size()));
}

} // namespace dwe::ui
