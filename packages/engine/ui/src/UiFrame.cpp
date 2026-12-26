#include <UiFrame.hpp>
#include <UiInputFeed.hpp>

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace dwe::ui {

namespace {

std::optional<UiEvent> uiEventOf(const platform::Event& event) {
  if (const auto* moved = std::get_if<platform::MouseMoved>(&event)) {
    return PointerMoved{.x = moved->x, .y = moved->y};
  }
  if (const auto* button = std::get_if<platform::MouseButtonChanged>(&event)) {
    return PointerButtonChanged{.button = static_cast<PointerButton>(button->button),
                                .down = button->down};
  }
  if (const auto* wheel = std::get_if<platform::MouseWheelMoved>(&event)) {
    return WheelMoved{.x = wheel->x, .y = wheel->y};
  }
  if (std::holds_alternative<platform::FocusLost>(event)) {
    return InputFocusLost{};
  }
  if (const auto* resized = std::get_if<platform::WindowResized>(&event)) {
    return ViewResized{.width = resized->width, .height = resized->height};
  }
  return std::nullopt;
}

static_assert(PointerButtonCount == platform::MouseButtonCount);
static_assert(static_cast<int>(PointerButton::Forward) ==
              static_cast<int>(platform::MouseButton::Forward));

} // namespace

bool UiFrame::handleEvent(const platform::Event& event) {
  const std::optional<UiEvent> uiEvent = uiEventOf(event);
  return uiEvent && calls_.handleEvent(*uiEvent);
}

void UiFrame::tick(const input::InputState& input, double seconds) {
  input_.bind(input);
  calls_.tick(seconds);
}

void UiFrame::setMenuDirections(MenuDirections directions) {
  input_.setMenuDirections(directions);
}

void UiFrame::update() {
  calls_.update();
  gfx_.submit(calls_.drawList());
}

bool UiFrame::capturesInput() const {
  return calls_.capturesInput();
}

bool UiFrame::hasModal() const {
  return calls_.hasModal();
}

void UiFrame::setDirectionsFree(bool free) {
  calls_.setDirectionsFree(free);
}

std::vector<std::string> UiFrame::promptActions() const {
  return calls_.promptActions();
}

std::optional<UiFrame::Area> UiFrame::editingField() const {
  return calls_.editingField();
}

std::vector<UiCommand> UiFrame::takeCommands() {
  return calls_.takeCommands();
}

UiValue UiFrame::reported(std::string_view name) const {
  return calls_.reported(name);
}

std::vector<UiCue> UiFrame::takeCues() {
  return calls_.takeCues();
}

void UiFrame::setSetting(std::string_view name, UiValue value) {
  calls_.setSetting(name, std::move(value));
}

UiValue UiFrame::setting(std::string_view name) const {
  return calls_.setting(name);
}

std::size_t UiFrame::fireEvent(std::string_view event, const UiArguments& table) {
  return calls_.fireEvent(event, table);
}

} // namespace dwe::ui
