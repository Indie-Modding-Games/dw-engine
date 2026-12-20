#include <AssetsPak.hpp>
#include <ContentTeamPacks.hpp>
#include <FileSystem.hpp>
#include <PlatformAppFolders.hpp>
#include <PlatformProcess.hpp>

#include <cstdlib>
#include <format>
#include <memory>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "../folder.hpp"

namespace dwe::content {
namespace {

constexpr std::string_view TeamPacksFolderName = "packs";
constexpr std::string_view GamePackFolderName = "game";
constexpr std::string_view MacBundleResourcesFolderName = "Resources";

std::string archiveName(std::string_view pack) {
  return std::format("{}{}", pack, assets::PakExtension);
}

core::Result<std::unique_ptr<assets::PakFileSystem>> openArchive(const std::filesystem::path& packs,
                                                                 std::string_view pack) {
  return assets::PakFileSystem::open(packs / archiveName(pack));
}

} // namespace

std::vector<std::filesystem::path>
teamPacksCandidates(const std::optional<std::filesystem::path>& executableFolder) {
  std::vector<std::filesystem::path> candidates;
  if (executableFolder) {
    candidates.push_back(executableFolder->parent_path() / TeamPacksFolderName);
    // A macOS application bundle: the programs in Contents/MacOS, the packs in Contents/Resources.
    candidates.push_back(executableFolder->parent_path() / MacBundleResourcesFolderName /
                         TeamPacksFolderName);
  }
  if (const auto files = platform::androidFilesFolder()) {
    candidates.push_back(*files / TeamPacksFolderName);
  }
#ifdef DWE_TEAM_PACKS
  candidates.emplace_back(DWE_TEAM_PACKS);
#endif
  return candidates;
}

std::optional<std::filesystem::path> givenUiPacksFolder() {
#ifdef DWE_PACKAGE
  return std::nullopt;
#else
  const char* folder = std::getenv("DWE_UI_PACKS");
  return folder != nullptr && *folder != '\0' ? std::optional{std::filesystem::path{folder}}
                                              : std::nullopt;
#endif
}

std::optional<std::filesystem::path> uiPacksFolder() {
  if (auto given = givenUiPacksFolder()) {
    return given;
  }
#if defined(DWE_UI_PACKS) && !defined(DWE_PACKAGE)
  return std::filesystem::path{DWE_UI_PACKS};
#else
  return std::nullopt;
#endif
}

bool hasTeamGamePack(const std::filesystem::path& folder) {
  std::error_code error;
  const bool archive =
      std::filesystem::is_regular_file(folder / archiveName(GamePackFolderName), error);
#ifdef DWE_PACKAGE
  return archive;
#else
  return archive || isFolder(folder / GamePackFolderName);
#endif
}

std::filesystem::path teamPacksFolder() {
  const auto folder = platform::executableFolder();
  const auto candidates = teamPacksCandidates(folder ? std::optional{*folder} : std::nullopt);
  for (const std::filesystem::path& candidate : candidates) {
    if (hasTeamGamePack(candidate)) {
      return candidate;
    }
  }
  return candidates.empty() ? std::filesystem::path{TeamPacksFolderName} : candidates.back();
}

core::Result<std::vector<std::byte>>
readTeamPackFile(const std::filesystem::path& packs, std::string_view pack, std::string_view path) {
#ifndef DWE_PACKAGE
  if (isFolder(packs / pack)) {
    return assets::DiskFileSystem{}.readFile(packs / pack / path);
  }
#endif
  auto archive = openArchive(packs, pack);
  if (!archive) {
    return std::unexpected{archive.error()};
  }
  return (*archive)->readFile(packs / archiveName(pack) / path);
}

core::Result<std::vector<std::string>> listTeamPackFiles(const std::filesystem::path& packs,
                                                         std::string_view pack,
                                                         std::string_view folder) {
#ifndef DWE_PACKAGE
  if (isFolder(packs / pack)) {
    return assets::DiskFileSystem{}.listFiles(packs / pack / folder);
  }
#endif
  auto archive = openArchive(packs, pack);
  if (!archive) {
    return std::unexpected{archive.error()};
  }
  const std::string prefix = std::format("{}/", folder);
  std::vector<std::string> files;
  for (const assets::PakEntry& entry : (*archive)->entries()) {
    if (entry.path.starts_with(prefix)) {
      files.push_back(entry.path.substr(prefix.size()));
    }
  }
  return files;
}

} // namespace dwe::content
