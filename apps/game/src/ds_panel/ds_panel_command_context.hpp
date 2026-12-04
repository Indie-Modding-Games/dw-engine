#pragma once

#include <InputState.hpp>
#include <Ui.hpp>

namespace dwe::app {

class PlaySession;

// What the DS panel's commands act on.
struct DsPanelCommandContext {
  ui::Ui& ui;
  input::InputState& input;
  PlaySession* play = nullptr;
};

} // namespace dwe::app
