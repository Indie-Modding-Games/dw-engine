#include <DebugTuningDock.hpp>

#include <imgui.h>

#include <utility>

#include "TuningPanel.hpp"

namespace dwe::debug {

namespace {

constexpr const char* ToggleLabel = "tuning panel";

} // namespace

TuningDock::TuningDock() = default;

TuningDock::~TuningDock() = default;

void TuningDock::attach(const TuningTarget& target) {
  panel_ = std::make_unique<TuningPanel>(target);
}

void TuningDock::addTab(TuningTab tab) {
  if (panel_) {
    panel_->addTab(std::move(tab));
  }
}

void TuningDock::detach() {
  panel_.reset();
}

bool TuningDock::attached() const {
  return panel_ != nullptr;
}

void TuningDock::open() {
  open_ = true;
}

void TuningDock::drawToggle() {
  if (panel_) {
    ImGui::Checkbox(ToggleLabel, &open_);
  }
}

void TuningDock::draw() {
  if (open_ && panel_) {
    panel_->draw(open_);
  }
}

} // namespace dwe::debug
