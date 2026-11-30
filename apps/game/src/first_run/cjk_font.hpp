#pragma once

#include <string_view>

namespace dwe::app::first_run {

// A font of the game pack with the glyphs of the languages whose code starts with `language`.
struct CjkFont {
  std::string_view language;
  std::string_view file;
};

} // namespace dwe::app::first_run
