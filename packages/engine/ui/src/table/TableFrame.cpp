#include <tuple>
#include <variant>

#include "table/TableCalls.hpp"

namespace dwe::ui {
namespace {

std::int32_t pixels(float value) {
  return static_cast<std::int32_t>(value);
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
  if (const auto* moved = std::get_if<PointerMoved>(&event)) {
    made.type = DWE_UI_EV_POINTER_MOVE;
    made.x = pixels(moved->x);
    made.y = pixels(moved->y);
  } else if (const auto* button = std::get_if<PointerButtonChanged>(&event)) {
    made.type = button->down ? DWE_UI_EV_POINTER_DOWN : DWE_UI_EV_POINTER_UP;
    made.button = static_cast<std::uint32_t>(button->button);
  } else if (const auto* wheel = std::get_if<WheelMoved>(&event)) {
    made.type = DWE_UI_EV_WHEEL;
    made.dx = pixels(wheel->x);
    made.dy = pixels(wheel->y);
  }
  return made;
}

std::uint32_t deviceOf(const dwe_ui_host& host) {
  return host.input != nullptr ? host.input->device(host.user) : DWE_UI_DEVICE_KEYBOARD_MOUSE;
}

double nowOf(const dwe_ui_host& host) {
  return host.now_seconds != nullptr ? host.now_seconds(host.user) : 0.0;
}

} // namespace

bool TableFrame::handleEvent(const UiEvent& event) {
  if (link_->frame().event == nullptr || std::holds_alternative<ViewResized>(event)) {
    return false;
  }
  const dwe_ui_event made = eventOf(event);
  return link_->frame().event(link_->backend(), &made) != 0;
}

void TableFrame::tick(double seconds) {
  link_->frame().tick(link_->backend(), nullptr, 0, deviceOf(*link_->host), seconds);
}

void TableFrame::update() {
  const std::vector<dwe_ui_key> changed = link_->store->takeChanged();
  if (!changed.empty()) {
    link_->frame().settings_changed(link_->backend(), changed.data(),
                                    static_cast<std::uint32_t>(changed.size()));
  }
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
  return {};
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
  return link_->store->takeCommands();
}

UiValue TableFrame::reported(std::string_view name) const {
  return link_->store->reported(name);
}

std::vector<UiCue> TableFrame::takeCues() {
  return link_->store->takeCues();
}

void TableFrame::setSetting(std::string_view name, UiValue value) {
  std::ignore = link_->store->setSetting(name, value);
}

UiValue TableFrame::setting(std::string_view name) const {
  return link_->store->setting(name);
}

std::size_t TableFrame::fireEvent(std::string_view event, const UiArguments& /*table*/) {
  const std::optional<dwe_ui_key> key = link_->store->keys().key(DWE_UI_K_EVENT, event);
  if (!key) {
    return 0;
  }
  return link_->frame().fire_event(link_->backend(), *key, nullptr, 0);
}

} // namespace dwe::ui
