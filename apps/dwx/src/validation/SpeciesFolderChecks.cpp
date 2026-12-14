#include "validation/SpeciesFolderChecks.hpp"

#include <CoreMessage.hpp>
#include <FileSystem.hpp>
#include <SpeciesPacks.hpp>

#include <filesystem>
#include <string>
#include <string_view>
#include <system_error>

#include "messages.hpp"

namespace dwe::dwx::validation {

namespace {

constexpr std::string_view SpeciesSubfolder = "species";

} // namespace

std::size_t checkSpeciesFolders(std::span<const assets::FoundPack> packs,
                                std::vector<ValidationProblem>& problems) {
  std::size_t checked = 0;
  for (const assets::FoundPack& pack : packs) {
    const std::filesystem::path folder = pack.path / SpeciesSubfolder;
    std::error_code error;
    if (pack.kind != assets::FoundPack::Kind::Folder ||
        !std::filesystem::is_directory(folder, error)) {
      continue;
    }
    const species::SpeciesPacks read{folder};
    checked += read.species().size() + read.leftOut().size();
    for (const species::SpeciesLeftOut& left : read.leftOut()) {
      problems.push_back(
          {.file = assets::pathText(folder / left.folder),
           .line = 0,
           .column = 0,
           .message = core::formatMessage(messages::ValidateSpeciesLeftOut, left.reason)});
    }
  }
  return checked;
}

core::Result<std::vector<std::string>>
WithoutSpeciesFolders::listFiles(const std::filesystem::path& folder) const {
  auto files = files_->listFiles(folder);
  if (files) {
    const std::string prefix = std::string{SpeciesSubfolder} + "/";
    std::erase_if(*files, [&](const std::string& file) { return file.starts_with(prefix); });
  }
  return files;
}

} // namespace dwe::dwx::validation
