#pragma once

#include <filesystem>
#include <string>

namespace dwe::app {

// Notes beside the archive each start that sets out to make it, and forgets them when that start
// ends well or badly but alive. A device where the work kills the game is left with the pack's own
// clips after two of them, instead of dying on every start; another manifest counts from zero.
class DrawnClipsTries {
public:
  DrawnClipsTries(const std::filesystem::path& archive, std::string manifest);

  [[nodiscard]] bool spent() const;
  void begin() const;
  void end() const;

private:
  std::filesystem::path file_;
  std::string manifest_;
};

} // namespace dwe::app
