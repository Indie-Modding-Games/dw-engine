#pragma once

#include "weather/FieldMist.hpp"

namespace dwe::app {

// How much of what is behind a finished map's mist its two layers hide together where both are
// thickest, from 0 to 1.
[[nodiscard]] float mistCover(const MistTextures& textures);

// How strongly a character is drawn again over a mist that hides so much, so that it never loses
// more than half of itself.
[[nodiscard]] float shownOverMist(float cover);

} // namespace dwe::app
