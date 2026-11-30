#include "custom_images.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iterator>
#include <string>
#include <system_error>

namespace dwe::app {

namespace {

namespace fs = std::filesystem;

constexpr std::string_view PackFolder = "pack";
constexpr std::string_view StateFile = "state.json";
constexpr std::string_view PngExtension = ".png";

std::string lower(std::string_view text) {
  std::string out{text};
  std::ranges::transform(out, out.begin(),
                         [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return out;
}

fs::path root(const fs::path& data) {
  return data / CustomImagesFolder;
}

} // namespace

fs::path customImagesPack(const fs::path& data) {
  return root(data) / PackFolder;
}

std::size_t customImageCount(const fs::path& data) {
  std::error_code error;
  const fs::path pack = customImagesPack(data);
  if (!fs::is_directory(pack, error)) {
    return 0;
  }
  std::size_t count = 0;
  for (fs::recursive_directory_iterator it{pack, error}, end; !error && it != end;
       it.increment(error)) {
    if (it->is_regular_file(error) && lower(it->path().extension().string()) == PngExtension) {
      ++count;
    }
  }
  return count;
}

bool customImagesEnabled(const fs::path& data) {
  std::ifstream stream{root(data) / StateFile, std::ios::binary};
  const std::string text{std::istreambuf_iterator<char>{stream}, std::istreambuf_iterator<char>{}};
  // {"enabled":false} turns it off; anything else (also a file that is missing) leaves it on.
  std::string compact;
  std::ranges::copy_if(text, std::back_inserter(compact), [](char c) { return c != ' '; });
  return compact.find("\"enabled\":false") == std::string::npos;
}

std::optional<fs::path> activeCustomImagesPack(const fs::path& data) {
  if (!customImagesEnabled(data) || customImageCount(data) == 0) {
    return std::nullopt;
  }
  return customImagesPack(data);
}

} // namespace dwe::app
