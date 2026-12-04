#pragma once

#include <Ui.hpp>
#include <dwe/input/input_state.hpp>

namespace dwe::app {

class PlaySession;

// What the DS panel's commands act on.
struct DsPanelCommandContext {
  ui::Ui& ui;
  input::InputState& input;
  PlaySession* play = nullptr;
};

} // namespace dwe::app
