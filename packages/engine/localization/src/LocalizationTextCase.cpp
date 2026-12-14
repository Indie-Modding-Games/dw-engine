#include <LocalizationTextCase.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace dwe::localization {
namespace {

struct Decoded {
  char32_t codepoint = 0;
  std::size_t length = 1;
  bool valid = false;
};

Decoded decode(std::string_view text, std::size_t at) {
  const auto lead = static_cast<std::uint8_t>(text[at]);
  std::size_t length = 0;
  char32_t codepoint = 0;
  if (lead < 0x80U) {
    return {.codepoint = lead, .length = 1, .valid = true};
  }
  if ((lead & 0xE0U) == 0xC0U) {
    length = 2;
    codepoint = lead & 0x1FU;
  } else if ((lead & 0xF0U) == 0xE0U) {
    length = 3;
    codepoint = lead & 0x0FU;
  } else if ((lead & 0xF8U) == 0xF0U) {
    length = 4;
    codepoint = lead & 0x07U;
  } else {
    return {};
  }
  if (at + length > text.size()) {
    return {};
  }
  for (std::size_t i = 1; i < length; ++i) {
    const auto next = static_cast<std::uint8_t>(text[at + i]);
    if ((next & 0xC0U) != 0x80U) {
      return {};
    }
    codepoint = (codepoint << 6U) | (next & 0x3FU);
  }
  return {.codepoint = codepoint, .length = length, .valid = true};
}

void encode(std::string& out, char32_t codepoint) {
  if (codepoint < 0x80U) {
    out.push_back(static_cast<char>(codepoint));
  } else if (codepoint < 0x800U) {
    out.push_back(static_cast<char>(0xC0U | (codepoint >> 6U)));
    out.push_back(static_cast<char>(0x80U | (codepoint & 0x3FU)));
  } else if (codepoint < 0x10000U) {
    out.push_back(static_cast<char>(0xE0U | (codepoint >> 12U)));
    out.push_back(static_cast<char>(0x80U | ((codepoint >> 6U) & 0x3FU)));
    out.push_back(static_cast<char>(0x80U | (codepoint & 0x3FU)));
  } else {
    out.push_back(static_cast<char>(0xF0U | (codepoint >> 18U)));
    out.push_back(static_cast<char>(0x80U | ((codepoint >> 12U) & 0x3FU)));
    out.push_back(static_cast<char>(0x80U | ((codepoint >> 6U) & 0x3FU)));
    out.push_back(static_cast<char>(0x80U | (codepoint & 0x3FU)));
  }
}

bool pairedOddSmall(char32_t c) {
  return (c >= 0x100U && c <= 0x12FU) || (c >= 0x132U && c <= 0x137U) ||
         (c >= 0x14AU && c <= 0x177U) || (c >= 0x1A0U && c <= 0x1A5U) ||
         (c >= 0x1DEU && c <= 0x1EFU) || (c >= 0x1F8U && c <= 0x21FU) ||
         (c >= 0x222U && c <= 0x233U) || (c >= 0x1E00U && c <= 0x1E95U) ||
         (c >= 0x1EA0U && c <= 0x1EFFU) || (c >= 0x460U && c <= 0x481U) ||
         (c >= 0x48AU && c <= 0x4BFU) || (c >= 0x4D0U && c <= 0x52FU);
}

// From Ĺ to ň, from Ź to ž, Ư, Ƴ to ƶ, Ǎ to ǜ and Ӂ to ӎ the capital sits on the odd code point.
bool pairedEvenSmall(char32_t c) {
  return (c >= 0x139U && c <= 0x148U) || (c >= 0x179U && c <= 0x17EU) ||
         (c >= 0x1AFU && c <= 0x1B0U) || (c >= 0x1B3U && c <= 0x1B6U) ||
         (c >= 0x1CDU && c <= 0x1DCU) || (c >= 0x4C1U && c <= 0x4CEU);
}

char32_t greekCapitalWithoutAccent(char32_t c) {
  switch (c) {
  case 0x386U:
  case 0x3ACU:
    return 0x391U;
  case 0x388U:
  case 0x3ADU:
    return 0x395U;
  case 0x389U:
  case 0x3AEU:
    return 0x397U;
  case 0x38AU:
  case 0x3AFU:
    return 0x399U;
  case 0x38CU:
  case 0x3CCU:
    return 0x39FU;
  case 0x38EU:
  case 0x3CDU:
    return 0x3A5U;
  case 0x38FU:
  case 0x3CEU:
    return 0x3A9U;
  case 0x390U:
    return 0x3AAU;
  case 0x3B0U:
    return 0x3ABU;
  default:
    return 0;
  }
}

bool greekVowelWithAccent(char32_t c) {
  return c == 0x3ACU || c == 0x3ADU || c == 0x3AFU || c == 0x3CCU || c == 0x3CDU || c == 0x386U ||
         c == 0x388U || c == 0x38AU || c == 0x38CU || c == 0x38EU;
}

bool greekLetter(char32_t c) {
  return (c >= 0x386U && c <= 0x3FFU) || (c >= 0x1F00U && c <= 0x1FFFU);
}

bool turkic(std::string_view language) {
  return language.starts_with("tr") || language.starts_with("az");
}

char32_t toUpper(char32_t c, bool dottedI) {
  if (c >= U'a' && c <= U'z') {
    return dottedI && c == U'i' ? 0x130U : c - 0x20U;
  }
  if (c >= 0xE0U && c <= 0xFEU && c != 0xF7U) {
    return c - 0x20U;
  }
  if (const char32_t greek = greekCapitalWithoutAccent(c); greek != 0) {
    return greek;
  }
  switch (c) {
  case 0xFFU:
    return 0x178U; // ÿ, whose capital is in Latin Extended-A
  case 0x131U:
    return U'I'; // dotless ı
  case 0x17FU:
    return U'S'; // long ſ
  case 0x3C2U:
    return 0x3A3U; // final sigma
  default:
    break;
  }
  if ((c >= 0x3B1U && c <= 0x3CBU) || (c >= 0x430U && c <= 0x44FU)) {
    return c - 0x20U;
  }
  if (c >= 0x450U && c <= 0x45FU) {
    return c - 0x50U;
  }
  if (pairedOddSmall(c)) {
    return (c & 1U) == 1U ? c - 1U : c;
  }
  if (pairedEvenSmall(c)) {
    return (c & 1U) == 0U ? c - 1U : c;
  }
  if (c == 0x4CFU) {
    return 0x4C0U;
  }
  return c;
}

char32_t toLower(char32_t c, bool dottedI) {
  if (c >= U'A' && c <= U'Z') {
    return dottedI && c == U'I' ? 0x131U : c + 0x20U;
  }
  if ((c >= 0xC0U && c <= 0xDEU && c != 0xD7U) || (c >= 0x391U && c <= 0x3ABU && c != 0x3A2U) ||
      (c >= 0x410U && c <= 0x42FU)) {
    return c + 0x20U;
  }
  switch (c) {
  case 0x178U:
    return 0xFFU;
  case 0x130U:
    return U'i'; // İ
  case 0x386U:
    return 0x3ACU;
  case 0x38CU:
    return 0x3CCU;
  case 0x4C0U:
    return 0x4CFU;
  default:
    break;
  }
  if (c >= 0x388U && c <= 0x38AU) {
    return c + 0x25U;
  }
  if (c == 0x38EU || c == 0x38FU) {
    return c + 0x3FU;
  }
  if (c >= 0x400U && c <= 0x40FU) {
    return c + 0x50U;
  }
  if (pairedOddSmall(c)) {
    return (c & 1U) == 0U ? c + 1U : c;
  }
  if (pairedEvenSmall(c)) {
    return (c & 1U) == 1U ? c + 1U : c;
  }
  return c;
}

std::vector<char32_t> decoded(std::string_view text, std::string& broken,
                              std::vector<std::size_t>& brokenAt) {
  std::vector<char32_t> characters;
  characters.reserve(text.size());
  for (std::size_t at = 0; at < text.size();) {
    const Decoded one = decode(text, at);
    if (!one.valid) {
      brokenAt.push_back(characters.size());
      broken.push_back(text[at]);
      characters.push_back(0);
    } else {
      characters.push_back(one.codepoint);
    }
    at += one.length;
  }
  return characters;
}

std::string encoded(const std::vector<char32_t>& characters, std::string_view broken,
                    const std::vector<std::size_t>& brokenAt) {
  std::string out;
  out.reserve(characters.size());
  std::size_t next = 0;
  for (std::size_t i = 0; i < characters.size(); ++i) {
    if (next < brokenAt.size() && brokenAt[next] == i) {
      out.push_back(broken[next++]);
    } else {
      encode(out, characters[i]);
    }
  }
  return out;
}

} // namespace

std::string upperCase(std::string_view text, std::string_view language) {
  std::string broken;
  std::vector<std::size_t> brokenAt;
  const std::vector<char32_t> characters = decoded(text, broken, brokenAt);
  const bool dottedI = turkic(language);
  std::vector<char32_t> upper;
  upper.reserve(characters.size() + 1);
  std::vector<std::size_t> brokenAfter;
  for (std::size_t i = 0; i < characters.size(); ++i) {
    const char32_t c = characters[i];
    if (std::ranges::contains(brokenAt, i)) {
      brokenAfter.push_back(upper.size());
      upper.push_back(0);
      continue;
    }
    const char32_t before = i > 0 ? characters[i - 1] : 0;
    if ((c == 0x301U || c == 0x342U) && greekLetter(before)) {
      continue; // a combining accent over a Greek capital
    }
    if (c == 0xDFU) {
      upper.push_back(U'S');
      upper.push_back(U'S');
    } else if (greekVowelWithAccent(before) && (c == 0x3B9U || c == 0x3C5U)) {
      upper.push_back(c == 0x3B9U ? 0x3AAU : 0x3ABU);
    } else {
      upper.push_back(toUpper(c, dottedI));
    }
  }
  return encoded(upper, broken, brokenAfter);
}

std::string lowerCase(std::string_view text, std::string_view language) {
  std::string broken;
  std::vector<std::size_t> brokenAt;
  std::vector<char32_t> characters = decoded(text, broken, brokenAt);
  const bool dottedI = turkic(language);
  for (std::size_t i = 0; i < characters.size(); ++i) {
    if (std::ranges::contains(brokenAt, i)) {
      continue;
    }
    const char32_t c = characters[i];
    const bool wordEnds = i + 1 == characters.size() || !greekLetter(characters[i + 1]);
    const bool inWord = i > 0 && greekLetter(characters[i - 1]);
    characters[i] = c == 0x3A3U && inWord && wordEnds ? 0x3C2U : toLower(c, dottedI);
  }
  return encoded(characters, broken, brokenAt);
}

} // namespace dwe::localization
