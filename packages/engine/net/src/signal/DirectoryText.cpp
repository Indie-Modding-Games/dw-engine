#include <NetSignal.hpp>

namespace dwe::net {

namespace {

// The code point that starts at `at` of UTF-8 text, and how many bytes it takes (0 when it is not
// well formed).
std::pair<char32_t, std::size_t> codePointAt(std::string_view text, std::size_t at) {
  const auto byte = static_cast<unsigned char>(text[at]);
  std::size_t length = 0;
  char32_t point = 0;
  if (byte < 0x80) {
    return {byte, 1};
  }
  if ((byte & 0xE0U) == 0xC0U) {
    length = 2;
    point = byte & 0x1FU;
  } else if ((byte & 0xF0U) == 0xE0U) {
    length = 3;
    point = byte & 0x0FU;
  } else if ((byte & 0xF8U) == 0xF0U) {
    length = 4;
    point = byte & 0x07U;
  } else {
    return {0, 0};
  }
  if (at + length > text.size()) {
    return {0, 0};
  }
  for (std::size_t next = 1; next < length; ++next) {
    const auto continuation = static_cast<unsigned char>(text[at + next]);
    if ((continuation & 0xC0U) != 0x80U) {
      return {0, 0};
    }
    point = (point << 6U) | (continuation & 0x3FU);
  }
  return {point, length};
}

// A letter the directory takes in a nickname (limits.ts: NAME).
bool nameLetter(char32_t point) {
  const bool ascii = (point >= U'a' && point <= U'z') || (point >= U'A' && point <= U'Z') ||
                     (point >= U'0' && point <= U'9') || point == U' ' || point == U'.' ||
                     point == U'_' || point == U'\'' || point == U'-';
  // The Latin letters with accents, without × and ÷.
  const bool accented = point >= 0xC0 && point <= 0x24F && point != 0xD7 && point != 0xF7;
  return ascii || accented;
}

constexpr std::size_t DirectoryNameLength = 16;

} // namespace

std::optional<std::string> normalizedRoomCode(std::string_view typed) {
  std::string code;
  for (const char letter : typed) {
    if (letter == ' ' || letter == '-') {
      continue;
    }
    const char upper =
        letter >= 'a' && letter <= 'z' ? static_cast<char>(letter - 'a' + 'A') : letter;
    if (!RoomAlphabet.contains(upper)) {
      return std::nullopt;
    }
    code.push_back(upper);
  }
  if (code.size() != RoomCodeLength) {
    return std::nullopt;
  }
  return code;
}

std::string directoryName(std::string_view name) {
  std::string kept;
  std::size_t letters = 0;
  for (std::size_t at = 0; at < name.size() && letters < DirectoryNameLength;) {
    const auto [point, length] = codePointAt(name, at);
    if (length == 0) {
      ++at;
      continue;
    }
    if (nameLetter(point) && !(point == U' ' && (kept.empty() || kept.ends_with(' ')))) {
      kept.append(name.substr(at, length));
      ++letters;
    }
    at += length;
  }
  while (kept.ends_with(' ')) {
    kept.pop_back();
  }
  return kept;
}

std::string compatKey(std::string_view mode, std::string_view version, std::string_view content) {
  constexpr std::size_t ContentLetters = 16;
  constexpr std::size_t KeyLetters = 64;
  std::string key{mode};
  key += '-';
  key += version;
  key += '-';
  key += content.substr(0, ContentLetters);
  for (char& letter : key) {
    const bool kept = (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z') ||
                      (letter >= '0' && letter <= '9') || letter == '.' || letter == '_' ||
                      letter == '-';
    if (!kept) {
      letter = '-';
    }
  }
  if (key.size() > KeyLetters) {
    key.resize(KeyLetters);
  }
  return key;
}

} // namespace dwe::net
