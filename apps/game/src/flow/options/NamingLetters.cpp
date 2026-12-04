#include "flow/options/NamingLetters.hpp"

#include <dwe/core/log.hpp>

#include <format>

#include "flow/options/NamingGrid.hpp"
#include "hangul_input.hpp"

namespace dwe::app {
namespace {

constexpr std::string_view Prefix = "naming_box";
// A space is an empty cell: it is no letter to start a name with (tickNamingBox: 0x8140 first).
constexpr std::string_view Blank = " ";

} // namespace

void NamingLetters::open(std::string_view name, std::size_t length) {
  length_ = length;
  letters_ = namingLettersOf(name);
  if (letters_.size() > length_) {
    letters_.resize(length_);
  }
}

NamingLetters::Write NamingLetters::write(const std::string& letter, bool joinsHangul) {
  if (letter == Blank && letters_.empty()) {
    core::logDebug("[port:story] tickNamingBox (script_menu.c:2813): a name starts with no space");
    return Write::Refused;
  }
  if (joinsHangul && isHangulJamo(letter) && !letters_.empty()) {
    if (const Write joined = joinLast(letter); joined != Write::Refused) {
      return joined;
    }
  }
  if (letters_.size() == length_) {
    letters_.back() = letter;
  } else {
    letters_.push_back(letter);
  }
  return letters_.size() == length_ ? Write::Full : Write::Written;
}

NamingLetters::Write NamingLetters::joinLast(const std::string& jamo) {
  const auto join = joinHangul(letters_.back(), jamo);
  if (!join || !ui_->fontsDraw(join->joined) ||
      (join->next && (letters_.size() >= length_ || !ui_->fontsDraw(*join->next)))) {
    return Write::Refused;
  }
  letters_.back() = join->joined;
  if (join->next) {
    letters_.push_back(*join->next);
  }
  return letters_.size() == length_ && join->next ? Write::Full : Write::Written;
}

bool NamingLetters::deleteLast(bool joinsHangul) {
  if (letters_.empty()) {
    return false;
  }
  if (const auto fewer = unjoinHangul(letters_.back()); fewer && joinsHangul) {
    letters_.back() = *fewer;
    return true;
  }
  // namingDeleteLast: the American version steps back before it clears, so a full name loses two.
  if (fullDeleteTakesTwo_ && letters_.size() == length_ && letters_.size() > 1) {
    letters_.resize(letters_.size() - 2);
  } else {
    letters_.pop_back();
  }
  return true;
}

std::string NamingLetters::text() const {
  std::string name;
  for (const std::string& letter : letters_) {
    name += letter;
  }
  while (!name.empty() && name.back() == ' ') {
    name.pop_back();
  }
  return name;
}

void NamingLetters::addSettings(screens::ScreenSettings& settings) const {
  // script_menu.c: renderNameDisplayBox: the name's box shows the letters so far, one per place,
  // and the skin draws the underscore under the next one.
  for (std::size_t letter = 0; letter < length_; ++letter) {
    settings.push_back({.name = std::format("{}.name.{}", Prefix, letter),
                        .value = letter < letters_.size() ? letters_[letter] : std::string{}});
  }
}

} // namespace dwe::app
