#pragma once

#include <dwe/signs/sign_font.hpp>
#include <dwe/signs/sign_painter.hpp>

#include <cstdint>
#include <span>
#include <string>
#include <string_view>

// How a sign's text is fitted to its box: the lines it breaks into and the size it is drawn at.
namespace dwe::signs::painter {

// The text's ink at a size, with its effects, in image pixels; and the letters the font lacks.
struct Measured {
  PixelPoint ink;
  std::int32_t missing = 0;
};

Measured measure(const Sign& sign, const SignFont& font, std::span<const std::string> lines,
                 float size);

SignTextLayout layOutInBox(const Sign& sign, std::string_view text, const SignFont& font,
                           PixelPoint box);

} // namespace dwe::signs::painter
