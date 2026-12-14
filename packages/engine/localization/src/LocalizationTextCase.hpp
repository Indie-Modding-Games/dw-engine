#pragma once

#include <string>
#include <string_view>

namespace dwe::localization {

// The text in capitals or small letters as its language writes them: Turkish and Azerbaijani pair i
// with İ and ı with I, Greek capitals drop their accents (an accented vowel's following ι or υ takes a
// diaeresis instead) and a small sigma ends a Greek word as ς.
[[nodiscard]] std::string upperCase(std::string_view text, std::string_view language = {});

[[nodiscard]] std::string lowerCase(std::string_view text, std::string_view language = {});

} // namespace dwe::localization
