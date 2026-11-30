#pragma once

#include <string_view>

namespace dwe::app::touch {

// A command of the touch fan that opens the partner menu on one of its pages.
struct FanCommandRoute {
  std::string_view fanCommand;
  std::string_view partnerMenuPage;
};

} // namespace dwe::app::touch
