#include "TextBlock.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace dwe::signs::painter {

std::string encodeUtf8(char32_t codePoint) {
  std::string text;
  const auto add = [&](std::uint32_t byte) { text.push_back(static_cast<char>(byte)); };
  const auto value = static_cast<std::uint32_t>(codePoint);
  if (value < 0x80U) {
    add(value);
  } else if (value < 0x800U) {
    add(0xC0U | (value >> 6U));
    add(0x80U | (value & 0x3FU));
  } else if (value < 0x10000U) {
    add(0xE0U | (value >> 12U));
    add(0x80U | ((value >> 6U) & 0x3FU));
    add(0x80U | (value & 0x3FU));
  } else {
    add(0xF0U | (value >> 18U));
    add(0x80U | ((value >> 12U) & 0x3FU));
    add(0x80U | ((value >> 6U) & 0x3FU));
    add(0x80U | (value & 0x3FU));
  }
  return text;
}

std::vector<std::string> linesOf(std::string_view text, bool vertical) {
  std::vector<std::string> lines;
  if (vertical) {
    for (const char32_t codePoint : decodeUtf8(text)) {
      if (codePoint != U'\n' && codePoint != U' ') {
        lines.push_back(encodeUtf8(codePoint == U'ー' ? U'｜' : codePoint));
      }
    }
    return lines;
  }
  std::size_t start = 0;
  while (true) {
    const std::size_t end = text.find('\n', start);
    lines.emplace_back(text.substr(start, end == std::string_view::npos ? end : end - start));
    if (end == std::string_view::npos) {
      return lines;
    }
    start = end + 1;
  }
}

Block layOut(const SignFont& font, std::span<const std::string> lines, float size,
             float letterSpacing, float lineSpacing) {
  Block block;
  const float step = font.lineHeight(size) * lineSpacing;
  bool first = true;
  for (std::size_t index = 0; index < lines.size(); ++index) {
    TextLine line = font.drawLine(lines[index], size, letterSpacing);
    const float baseline = static_cast<float>(index) * step;
    if (line.ink.width > 0) {
      const float top = baseline - line.baseline;
      const float bottom = top + static_cast<float>(line.ink.height);
      block.top = first ? top : std::min(block.top, top);
      block.bottom = first ? bottom : std::max(block.bottom, bottom);
      block.width = std::max(block.width, static_cast<float>(line.ink.width));
      first = false;
    }
    block.lines.push_back(std::move(line));
    block.baselines.push_back(baseline);
  }
  return block;
}

} // namespace dwe::signs::painter
