#pragma once

#include <UiFrame.hpp>

#include <cstdint>
#include <deque>
#include <string>
#include <utility>

namespace dwe::app {

// One line of the care HUD's notices: a text key and what it names.
struct CareToast {
  std::string key{};
  std::string name{};
  std::string thing{};
  std::int32_t number = 0;
};

// The care HUD's notices, one at a time for ToastSeconds each.
class CareToasts {
public:
  explicit CareToasts(ui::UiFrame& ui) : ui_(&ui) {}

  void push(CareToast toast) { toasts_.push_back(std::move(toast)); }
  // Counts the shown notice down; the next one comes up once it runs out.
  void tick(double seconds);
  // The first notice to the HUD, when none is counting down.
  void publish();

private:
  ui::UiFrame* ui_;
  std::deque<CareToast> toasts_;
  double seconds_ = 0.0;
  std::int32_t revision_ = 0;
};

} // namespace dwe::app
