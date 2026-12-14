#include "fonts/BidiRuns.hpp"

#include <SheenBidi/SheenBidi.h>

#include <cstddef>
#include <memory>
#include <type_traits>

namespace dwe::ui {
namespace {

bool rightToLeftLetter(char32_t c) {
  return (c >= 0x0590 && c <= 0x08FF) || (c >= 0xFB1D && c <= 0xFDFF) ||
         (c >= 0xFE70 && c <= 0xFEFF) || (c >= 0x10800 && c <= 0x10FFF) ||
         (c >= 0x1E800 && c <= 0x1EFFF);
}

template <auto Release> struct Releaser {
  void operator()(auto* object) const { Release(object); }
};

using Algorithm = std::unique_ptr<std::remove_pointer_t<SBAlgorithmRef>, Releaser<SBAlgorithmRelease>>;
using Paragraph = std::unique_ptr<std::remove_pointer_t<SBParagraphRef>, Releaser<SBParagraphRelease>>;
using Line = std::unique_ptr<std::remove_pointer_t<SBLineRef>, Releaser<SBLineRelease>>;

SBLevel baseLevel(Rml::Style::Direction direction) {
  switch (direction) {
  case Rml::Style::Direction::Rtl:
    return 1;
  case Rml::Style::Direction::Ltr:
    return 0;
  case Rml::Style::Direction::Auto:
    break;
  }
  return SBLevelDefaultLTR;
}

} // namespace

bool needsBidi(Rml::StringView line, Rml::Style::Direction direction) {
  if (direction == Rml::Style::Direction::Rtl) {
    return true;
  }
  for (Rml::StringIteratorU8 it{line}; it; ++it) {
    if (rightToLeftLetter(static_cast<char32_t>(*it))) {
      return true;
    }
  }
  return false;
}

std::vector<VisualRun> visualRuns(Rml::StringView line, Rml::Style::Direction direction) {
  if (line.size() == 0) {
    return {};
  }
  SBCodepointSequence sequence{SBStringEncodingUTF8, const_cast<char*>(line.begin()),
                               static_cast<SBUInteger>(line.size())};
  const Algorithm algorithm{SBAlgorithmCreate(&sequence)};
  const Paragraph paragraph{SBAlgorithmCreateParagraph(algorithm.get(), 0,
                                                       static_cast<SBUInteger>(line.size()),
                                                       baseLevel(direction))};
  if (!paragraph) {
    return {{.text = line, .rightToLeft = direction == Rml::Style::Direction::Rtl}};
  }
  const SBUInteger length = SBParagraphGetLength(paragraph.get());
  const Line bidiLine{SBParagraphCreateLine(paragraph.get(), 0, length)};
  std::vector<VisualRun> runs;
  const SBUInteger count = SBLineGetRunCount(bidiLine.get());
  const SBRun* found = SBLineGetRunsPtr(bidiLine.get());
  runs.reserve(count);
  for (SBUInteger i = 0; i < count; ++i) {
    const char* begin = line.begin() + found[i].offset;
    runs.push_back({.text = Rml::StringView{begin, begin + found[i].length},
                    .rightToLeft = (found[i].level & 1U) != 0});
  }
  if (length < static_cast<SBUInteger>(line.size())) {
    runs.push_back({.text = Rml::StringView{line.begin() + length, line.end()},
                    .rightToLeft = false});
  }
  return runs;
}

bool isRightToLeftLanguage(std::string_view language) {
  const std::string_view base = language.substr(0, language.find_first_of("_-"));
  return base == "ar" || base == "he" || base == "fa" || base == "ur";
}

std::string reversedCharacters(std::string_view text) {
  std::string reversed;
  reversed.reserve(text.size());
  std::size_t end = text.size();
  while (end > 0) {
    std::size_t begin = end - 1;
    while (begin > 0 && (static_cast<unsigned char>(text[begin]) & 0xC0U) == 0x80U) {
      --begin;
    }
    reversed.append(text.substr(begin, end - begin));
    end = begin;
  }
  return reversed;
}

} // namespace dwe::ui
