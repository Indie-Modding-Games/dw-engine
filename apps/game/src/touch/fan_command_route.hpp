#pragma once

#include <CommandId.hpp>

#include <string_view>

namespace dwe::app::touch {

// A button of the touch fan (input::touch::FanCommands) and the UI command it sends: praise, scold
// and sleep as the pause menu's entries; the bag and the partner open the partner menu on one of
// its pages.
struct FanCommandRoute {
  std::string_view fanCommand;
  contract::CommandId command;
  // The partner menu's page; empty for a command without a value.
  std::string_view partnerMenuPage;
};

} // namespace dwe::app::touch
