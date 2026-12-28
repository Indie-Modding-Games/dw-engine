#pragma once

#include <cstdint>
#include <string>

namespace dwe::app::test {

// A quiet mono sound of so many seconds.
inline std::string silentWav(std::uint32_t seconds) {
  constexpr std::uint32_t Rate = 8000;
  std::string file;
  const auto number = [&](std::uint32_t value, int bytes) {
    for (int byte = 0; byte < bytes; ++byte) {
      file.push_back(static_cast<char>((value >> (8 * byte)) & 0xFFU));
    }
  };
  const std::uint32_t size = seconds * Rate * 2;
  file += "RIFF";
  number(size + 36, 4);
  file += "WAVEfmt ";
  number(16, 4);
  number(1, 2);
  number(1, 2);
  number(Rate, 4);
  number(Rate * 2, 4);
  number(2, 2);
  number(16, 2);
  file += "data";
  number(size, 4);
  file.append(size, '\1');
  return file;
}

} // namespace dwe::app::test
