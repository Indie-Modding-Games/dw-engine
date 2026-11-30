#include "custom_images.hpp"

#include <dwe/core/yaml.hpp>
#include <dwe/localization/text_case.hpp>

#include <fstream>
#include <iterator>
#include <string>
#include <system_error>

namespace dwe::app {
namespace {

namespace fs = std::filesystem;

fs::path root(const fs::path& data) {
  return data / CustomImagesFolder;
}

bool isImage(const fs::directory_entry& entry, std::error_code& error) {
  return entry.is_regular_file(error) &&
         localization::lowerCase(entry.path().extension().string()) == CustomImageExtension;
}

} // namespace

fs::path customImagesPack(const fs::path& data) {
  return root(data) / CustomImagesPackFolder;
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
    if (isImage(*it, error)) {
      ++count;
    }
  }
  return count;
}

// The launcher writes the state as JSON, which reads as YAML; anything but enabled: false (a
// missing or broken file too) leaves the pack on.
bool customImagesEnabled(const fs::path& data) {
  std::ifstream stream{root(data) / CustomImagesStateFile, std::ios::binary};
  const std::string text{std::istreambuf_iterator<char>{stream}, std::istreambuf_iterator<char>{}};
  const auto state = core::parseYaml(text);
  if (!state || !state->isMapping()) {
    return true;
  }
  const core::YamlNode* enabled = state->find(CustomImagesEnabledKey);
  return enabled == nullptr || !enabled->isScalar() || enabled->text() != CustomImagesOff;
}

std::optional<fs::path> activeCustomImagesPack(const fs::path& data) {
  if (!customImagesEnabled(data) || customImageCount(data) == 0) {
    return std::nullopt;
  }
  return customImagesPack(data);
}

} // namespace dwe::app
