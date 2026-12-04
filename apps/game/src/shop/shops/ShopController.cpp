#include "ShopController.hpp"

#include <cstdint>
#include <variant>

#include "ShopFlow.hpp"

namespace dwe::app {
namespace {

std::int32_t numberOf(const ui::UiValue& value) {
  const double* number = std::get_if<double>(&value);
  return number == nullptr ? -1 : static_cast<std::int32_t>(*number);
}

} // namespace

bool ShopController::open() const {
  return flow_->active();
}

void ShopController::next() {
  flow_->next();
}

void ShopController::choose(const ui::UiValue& value) {
  flow_->choose(numberOf(value));
}

void ShopController::cursor(const ui::UiValue& value) {
  flow_->setCursor(numberOf(value));
}

void ShopController::pick(const ui::UiValue& value) {
  flow_->pick(numberOf(value));
}

void ShopController::amount(const ui::UiValue& value) {
  flow_->moveAmount(numberOf(value));
}

void ShopController::most() {
  flow_->takeMostAmount();
}

void ShopController::confirm() {
  flow_->confirm();
}

void ShopController::back() {
  flow_->back();
}

} // namespace dwe::app
