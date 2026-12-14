#pragma once

#include <CoreError.hpp>
#include <FileSystem.hpp>
#include <VirtualFileSystem.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "validate.hpp"

namespace dwe::dwx::validation {

// The species folders a pack folder brings (species/<id>/), read as the game reads the launcher's
// (species::SpeciesPacks): each one the game would leave out is a problem, with its reason. The
// number of folders checked.
std::size_t checkSpeciesFolders(std::span<const assets::FoundPack> packs,
                                std::vector<ValidationProblem>& problems);

// The packs' files without their species/ folders, which the stack cannot mount (an installed
// species' id is author.name) and checkSpeciesFolders reads instead.
class WithoutSpeciesFolders final : public assets::FileSystem {
public:
  explicit WithoutSpeciesFolders(const assets::FileSystem& files) : files_(&files) {}

  [[nodiscard]] core::Result<std::vector<std::string>>
  listFiles(const std::filesystem::path& folder) const override;
  [[nodiscard]] core::Result<std::vector<std::byte>>
  readFile(const std::filesystem::path& file) const override {
    return files_->readFile(file);
  }
  [[nodiscard]] core::Result<std::uint64_t>
  fileSize(const std::filesystem::path& file) const override {
    return files_->fileSize(file);
  }
  [[nodiscard]] core::Result<std::unique_ptr<assets::FileReader>>
  openFile(const std::filesystem::path& file) const override {
    return files_->openFile(file);
  }

private:
  const assets::FileSystem* files_;
};

} // namespace dwe::dwx::validation
