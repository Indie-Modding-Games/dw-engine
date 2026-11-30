#include <dwe/assets/file_system.hpp>
#include <dwe/content/cue_sheet.hpp>
#include <dwe/core/message.hpp>

#include <fstream>
#include <string>
#include <system_error>
#include <vector>

#include "../messages.hpp"
#include "../text.hpp"
#include "cue_sheet_writer.hpp"
#include "disc_image.hpp"

namespace dwe::content {

std::vector<std::string> missingCueFiles(const std::filesystem::path& image) {
  if (lowerCase(image.extension().string()) != disc_image::CueExtension) {
    return {};
  }
  std::ifstream sheet{image};
  std::vector<std::string> missing;
  for (std::string line; std::getline(sheet, line);) {
    const std::string text = trimmed(line);
    if (!text.starts_with(disc_image::CueFileCommand)) {
      continue;
    }
    // FILE "<name>" BINARY, or FILE <name> BINARY without quotes.
    std::string name;
    if (const auto open = text.find('"'); open != std::string::npos) {
      const auto close = text.find('"', open + 1);
      name =
          text.substr(open + 1, close == std::string::npos ? std::string::npos : close - open - 1);
    } else {
      const std::string rest = text.substr(disc_image::CueFileCommand.size());
      name = rest.substr(0, rest.find(' '));
    }
    std::error_code error;
    if (!name.empty() && !std::filesystem::exists(image.parent_path() / name, error)) {
      missing.push_back(name);
    }
  }
  return missing;
}

core::Result<std::filesystem::path> writeRawImageCueSheet(const std::filesystem::path& image) {
  std::filesystem::path sheet = image.parent_path() / disc_image::StagedCueName;
  std::ofstream cue{sheet, std::ios::binary | std::ios::trunc};
  cue << core::formatMessage(disc_image::RawImageCueSheet, assets::pathText(image.filename()),
                             disc_image::RawSectorSize);
  if (!cue.flush()) {
    return core::fail(core::formatMessage(messages::CannotWriteFile, assets::pathText(sheet)));
  }
  return sheet;
}

} // namespace dwe::content
