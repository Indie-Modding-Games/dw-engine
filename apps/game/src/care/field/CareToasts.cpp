#include "care/field/CareToasts.hpp"

namespace dwe::app {

namespace {

constexpr double CareToastSeconds = 3.5;

} // namespace

void CareToasts::tick(double seconds) {
  if (covered_ || seconds_ <= 0.0) {
    return;
  }
  seconds_ -= seconds;
  if (seconds_ <= 0.0) {
    toasts_.pop_front();
    publish();
  }
}

void CareToasts::publish() {
  const bool shown = !toasts_.empty();
  if (shown && seconds_ <= 0.0) {
    seconds_ = CareToastSeconds;
    const CareToast& toast = toasts_.front();
    ui_->setSetting("poop_care.toast.key", toast.key);
    ui_->setSetting("poop_care.toast.name", toast.name);
    ui_->setSetting("poop_care.toast.thing", toast.thing);
    ui_->setSetting("poop_care.toast.number", static_cast<double>(toast.number));
    ui_->setSetting("poop_care.toast.revision", static_cast<double>(++revision_));
  }
  ui_->setSetting(CareToastShownSetting, shown && !covered_);
}

void CareToasts::setCovered(bool covered) {
  if (covered != covered_) {
    covered_ = covered;
    publish();
  }
}

} // namespace dwe::app
