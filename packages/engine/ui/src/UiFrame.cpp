#include <UiFrame.hpp>

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::ui {

bool UiFrame::handleEvent(const platform::Event& event) {
  return calls_.handleEvent(event);
}

void UiFrame::tick(const input::InputState& input, double seconds) {
  calls_.tick(input, seconds);
}

void UiFrame::update() {
  calls_.update();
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
