#pragma once

#include <dwe/signs/sign_font.hpp>

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// The sign's text as lines of drawn letters.
namespace dwe::signs::painter {

// The text is drawn this many times larger than the image and averaged down, so letters a few
// pixels tall keep their shapes.
inline constexpr std::int32_t Supersample = 4;

std::string encodeUtf8(char32_t codePoint);

// The text's lines: one per newline, or one per letter when the sign is vertical.
std::vector<std::string> linesOf(std::string_view text, bool vertical);

// The text's lines drawn at a size, stacked by their baselines.
struct Block {
  std::vector<TextLine> lines;
  std::vector<float> baselines;
  float top = 0.0F;
  float bottom = 0.0F;
  float width = 0.0F;
};

Block layOut(const SignFont& font, std::span<const std::string> lines, float size,
             float letterSpacing, float lineSpacing);

} // namespace dwe::signs::painter
