#include "drawn_clips/DrawnClipsTries.hpp"

#include <fstream>
#include <ios>
#include <iterator>
#include <system_error>
#include <utility>

namespace dwe::app {

namespace {

constexpr int MostTries = 2;

std::string contents(const std::filesystem::path& file) {
  std::ifstream in{file, std::ios::binary};
  return {std::istreambuf_iterator<char>{in}, {}};
}

} // namespace

DrawnClipsTries::DrawnClipsTries(const std::filesystem::path& archive, std::string manifest)
    : file_{archive}, manifest_{std::move(manifest)} {
  file_ += ".tries";
}

bool DrawnClipsTries::spent() const {
  const std::string noted = contents(file_);
  int tries = 0;
  for (auto at = noted.find(manifest_); at != std::string::npos;
       at = noted.find(manifest_, at + manifest_.size())) {
    ++tries;
  }
  return tries >= MostTries;
}

void DrawnClipsTries::begin() const {
  std::error_code ignored;
  std::filesystem::create_directories(file_.parent_path(), ignored);
  std::ofstream{file_, std::ios::binary | std::ios::app} << manifest_;
}

void DrawnClipsTries::end() const {
  std::error_code ignored;
  std::filesystem::remove(file_, ignored);
}

} // namespace dwe::app
