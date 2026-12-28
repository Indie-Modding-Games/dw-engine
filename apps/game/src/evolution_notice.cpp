#include "evolution_notice.hpp"

#include <algorithm>
#include <cmath>

namespace dwe::app {

namespace {

constexpr float FillSteps = 20.0F;

} // namespace

bool CancelHold::step(bool down) {
  released_ = released_ || !down;
  frames_ = down && released_ ? std::min(frames_ + 1, Frames) : std::max(frames_ - Drain, 0);
  return frames_ >= Frames;
}

bool LifeWarning::update(bool enabled, bool shortLife, std::int64_t day, bool field,
                         double seconds) {
  if (!enabled) {
    left_ = 0.0;
    return false;
  }
  if (field && shortLife && warnedDay_ != day) {
    warnedDay_ = day;
    left_ = ShowSeconds;
    return true;
  }
  if (field) {
    left_ = left_ > seconds ? left_ - seconds : 0.0;
  }
  return false;
}

void LifeWarning::reset() {
  warnedDay_.reset();
  left_ = 0.0;
}

EvolutionNotice::EvolutionNotice(ui::Ui& ui) : ui_(&ui) {
  ui_->setSetting(EvolutionNoticeCancelSetting, false);
  ui_->setSetting(EvolutionNoticeFillSetting, 0.0);
  ui_->setSetting(EvolutionNoticeLifeSetting, false);
  ui_->setSetting(EvolutionNoticeStageSetting, 0.0);
  ui_->show(EvolutionNoticeDocument);
}

EvolutionNotice::~EvolutionNotice() {
  ui_->hide(EvolutionNoticeDocument);
}

void EvolutionNotice::update(std::optional<float> cancelFill, bool life, std::int32_t stage) {
  const bool cancel = cancelFill.has_value();
  const float fill = cancel ? std::round(*cancelFill * FillSteps) / FillSteps : 0.0F;
  if (fill != fill_) {
    fill_ = fill;
    ui_->setSetting(EvolutionNoticeFillSetting, static_cast<double>(fill));
  }
  if (cancel != cancel_) {
    cancel_ = cancel;
    ui_->setSetting(EvolutionNoticeCancelSetting, cancel);
  }
  if (life != life_) {
    life_ = life;
    ui_->setSetting(EvolutionNoticeLifeSetting, life);
  }
  if (stage != stage_) {
    stage_ = stage;
    ui_->setSetting(EvolutionNoticeStageSetting, static_cast<double>(stage));
  }
}

} // namespace dwe::app
