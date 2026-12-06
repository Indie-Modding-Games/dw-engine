#include <AssetId.hpp>
#include <AssetsLuaApi.hpp>
#include <ContentUserUiAddons.hpp>
#include <CoreError.hpp>
#include <CoreMessage.hpp>
#include <CoreYaml.hpp>

#include <algorithm>
#include <expected>
#include <format>
#include <map>
#include <optional>
#include <set>
#include <system_error>
#include <utility>

#include "messages.hpp"

namespace dwe::content {
namespace {

constexpr std::string_view ManifestFile = "pack.yaml";
constexpr std::string_view AddonsFolder = "ui/addons";
constexpr std::string_view AddonManifest = "addon.yaml";
// What macOS adds to the archives it makes: resource forks, never part of an addon.
constexpr std::string_view MacFolder = "__MACOSX";

std::span<const std::byte> bytesOf(std::string_view text) {
  return std::as_bytes(std::span{text.data(), text.size()});
}

// A .zip file name, of any case.
bool isZipName(std::string_view name) {
  constexpr std::string_view Extension = ".zip";
  if (name.size() <= Extension.size()) {
    return false;
  }
  const std::string_view end = name.substr(name.size() - Extension.size());
  return std::ranges::equal(end, Extension, [](char a, char b) {
    return (a >= 'A' && a <= 'Z' ? static_cast<char>(a - 'A' + 'a') : a) == b;
  });
}

// An archive entry no addon has: a hidden file or folder (as the folders on disk leave out) or
// what macOS adds to the archives it makes.
bool isIgnored(std::string_view name) {
  if (name.starts_with(std::string{MacFolder} + "/")) {
    return true;
  }
  return name.starts_with('.') || name.find("/.") != std::string_view::npos;
}

// The folder of an archive that holds addon.yaml: "" at its root, "<folder>/" when every file is in
// that one folder and it holds it, nothing for any other archive.
std::optional<std::string> addonRoot(const ZipArchive& zip) {
  std::optional<std::string> top;
  bool oneFolder = true;
  for (const ZipEntry& entry : zip.entries()) {
    if (isIgnored(entry.name)) {
      continue;
    }
    if (entry.name == AddonManifest) {
      return std::string{};
    }
    const std::size_t slash = entry.name.find('/');
    const std::string folder =
        slash == std::string::npos ? std::string{} : entry.name.substr(0, slash + 1);
    if (folder.empty() || (top && *top != folder)) {
      oneFolder = false;
    }
    top = top.value_or(folder);
  }
  if (oneFolder && top && zip.find(*top + std::string{AddonManifest}) != nullptr) {
    return top;
  }
  return std::nullopt;
}

// The id an addon.yaml declares, if it is one segment of an asset id (the folder it shows as).
// Whether it suits the rest of the manifest is ui::findUiAddons's to say, as for folders.
std::optional<std::string> declaredId(std::span<const std::byte> manifest) {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): YAML is read as text.
  const std::string_view text{reinterpret_cast<const char*>(manifest.data()), manifest.size()};
  auto tree = core::parseYaml(text);
  if (!tree || !tree->isMapping()) {
    return std::nullopt;
  }
  const core::YamlNode* id = tree->find("id");
  if (id == nullptr || !id->isScalar() || id->text().find('/') != std::string::npos ||
      !assets::AssetId::parse(id->text())) {
    return std::nullopt;
  }
  return id->text();
}

// The addons folder's archives, sorted, and its folders (each one an addon's id).
struct AddonFolderListing {
  std::vector<std::string> archives;
  std::set<std::string, std::less<>> folders;
};

// The folder an archive's addon sits in and the id its manifest declares.
struct ArchiveAddon {
  std::string prefix;
  std::string id;
};

AddonFolderListing listAddonsFolder(const std::filesystem::path& folder) {
  AddonFolderListing listing;
  std::error_code error;
  for (std::filesystem::directory_iterator entries{folder, error}, end; !error && entries != end;
       entries.increment(error)) {
    const std::string name = entries->path().filename().generic_string();
    std::error_code kind;
    if (name.starts_with('.')) {
      continue;
    }
    if (entries->is_directory(kind)) {
      listing.folders.insert(name);
    } else if (isZipName(name)) {
      listing.archives.push_back(name);
    }
  }
  std::ranges::sort(listing.archives);
  return listing;
}

std::string inArchive(const std::filesystem::path& archive, std::string_view message) {
  return core::formatMessage(messages::ZipInFile, assets::pathText(archive), message);
}

std::expected<ArchiveAddon, std::string> readAddon(const ZipArchive& zip,
                                                   const std::filesystem::path& archive) {
  std::optional<std::string> prefix = addonRoot(zip);
  if (!prefix) {
    return std::unexpected{inArchive(archive, messages::ZipNoManifest)};
  }
  auto manifest = zip.read(*zip.find(*prefix + std::string{AddonManifest}));
  if (!manifest) {
    return std::unexpected{std::move(manifest.error().message)};
  }
  std::optional<std::string> id = declaredId(*manifest);
  if (!id) {
    return std::unexpected{inArchive(archive, messages::ZipNoAddonId)};
  }
  return ArchiveAddon{.prefix = std::move(*prefix), .id = std::move(*id)};
}

// The entry of each file of the addon, by the path it mounts at. Every file must give its own
// asset id, as the folders' must, or the whole pack of the player's addons would not mount.
std::expected<std::map<std::string, std::size_t, std::less<>>, std::string>
addonFiles(const ZipArchive& zip, const ArchiveAddon& addon) {
  std::map<std::string, std::size_t, std::less<>> files;
  std::set<assets::AssetId> ids;
  for (std::size_t index = 0; index < zip.entries().size(); ++index) {
    const ZipEntry& entry = zip.entries()[index];
    const bool inAddon = !isIgnored(entry.name) && entry.name.starts_with(addon.prefix);
    const std::string inner = inAddon ? entry.name.substr(addon.prefix.size()) : std::string{};
    if (!inAddon || isIgnored(inner)) {
      continue;
    }
    std::string file = std::format("{}/{}/{}", AddonsFolder, addon.id, inner);
    auto asset = assets::assetIdOfFile(file);
    if (!asset) {
      return std::unexpected{
          core::formatMessage(messages::ZipBadFileName, entry.name, asset.error().message)};
    }
    if (!ids.insert(*asset).second) {
      return std::unexpected{
          core::formatMessage(messages::ZipBadFileName, entry.name,
                              std::format("another file gives {}", asset->str()))};
    }
    files.emplace(std::move(file), index);
  }
  return files;
}

} // namespace

UserUiAddonsFileSystem::UserUiAddonsFileSystem(std::filesystem::path root, const ZipLimits& limits)
    : root_{std::move(root)},
      manifest_{std::format("id: {}\nversion: 0.1.0\nlayer: user\napi: \"{}.{}\"\npriority: 0\n"
                            "name: \"Interfaces del jugador\"\n"
                            "description: \"Los addons de interfaz copiados en la carpeta de datos "
                            "del jugador.\"\n"
                            "dependencies:\n  - id: game\n    min_version: 0.1.0\n",
                            UserUiAddonsPack, assets::SupportedLuaApi.major,
                            assets::SupportedLuaApi.minor)} {
  openArchives(limits);
}

void UserUiAddonsFileSystem::openArchives(const ZipLimits& limits) {
  const AddonFolderListing listing = listAddonsFolder(root_ / AddonsFolder);
  // Each id an archive gives, and that archive.
  std::map<std::string, std::string, std::less<>> used;
  for (const std::string& name : listing.archives) {
    const std::filesystem::path path = root_ / AddonsFolder / name;
    LeftOutUiAddonArchive leftOut{
        .folder = std::format("{}/{}", AddonsFolder, name), .reason = {}, .shadowed = false};
    const auto leaveOut = [&](std::string reason) {
      leftOut.reason = std::move(reason);
      leftOut_.push_back(std::move(leftOut));
    };
    auto zip = ZipArchive::open(path, limits);
    auto addon = zip ? readAddon(*zip, path)
                     : std::expected<ArchiveAddon, std::string>{std::unexpect, zip.error().message};
    if (!addon) {
      leaveOut(std::move(addon.error()));
      continue;
    }
    leftOut.folder = std::format("{}/{}", AddonsFolder, addon->id);
    const auto first = used.find(addon->id);
    leftOut.shadowed = listing.folders.contains(addon->id) || first != used.end();
    if (leftOut.shadowed) {
      leaveOut(inArchive(
          path, listing.folders.contains(addon->id)
                    ? core::formatMessage(messages::ZipSameAsFolder, addon->id)
                    : core::formatMessage(messages::ZipSameAsZip, first->second, addon->id)));
      continue;
    }
    auto files = addonFiles(*zip, *addon);
    if (!files) {
      leaveOut(inArchive(path, files.error()));
      continue;
    }
    used.emplace(addon->id, assets::pathText(path));
    for (auto& [file, entry] : *files) {
      archiveFiles_.emplace(file, ArchiveFile{.archive = archives_.size(), .entry = entry});
    }
    archives_.push_back(std::move(*zip));
  }
}

bool UserUiAddonsFileSystem::hasAddons() const {
  if (!archiveFiles_.empty()) {
    return true;
  }
  auto files = disk_.listFiles(root_ / AddonsFolder);
  return files && std::ranges::any_of(*files, [](const std::string& file) {
           return file.find('/') != std::string::npos || !isZipName(file);
         });
}

std::string UserUiAddonsFileSystem::addonFile(const std::filesystem::path& file) const {
  const std::filesystem::path relative = file.lexically_normal().lexically_relative(root_);
  const std::string text = relative.generic_string();
  const std::string folder = std::string{AddonsFolder} + "/";
  if (!text.starts_with(folder) || text.find("..") != std::string::npos) {
    return {};
  }
  if (const std::string_view name = std::string_view{text}.substr(folder.size());
      name.find('/') == std::string_view::npos && isZipName(name)) {
    return {};
  }
  return text;
}

const UserUiAddonsFileSystem::ArchiveFile*
UserUiAddonsFileSystem::archiveFile(std::string_view addonFile) const {
  const auto found = archiveFiles_.find(addonFile);
  return found == archiveFiles_.end() ? nullptr : &found->second;
}

bool UserUiAddonsFileSystem::isManifest(const std::filesystem::path& file) const {
  return file.lexically_normal() == (root_ / ManifestFile).lexically_normal();
}

core::Result<const UserUiAddonsFileSystem::ArchiveFile*>
UserUiAddonsFileSystem::sourceOf(const std::filesystem::path& file) const {
  const std::string relative = addonFile(file);
  if (relative.empty()) {
    return core::fail(std::format("{} has no file {}", UserUiAddonsPack, file.generic_string()));
  }
  return archiveFile(relative);
}

core::Result<std::vector<std::string>>
UserUiAddonsFileSystem::listFiles(const std::filesystem::path& folder) const {
  if (folder.lexically_normal() != root_.lexically_normal()) {
    return core::fail(std::format("{} lists only its root", UserUiAddonsPack));
  }
  std::vector<std::string> files{std::string{ManifestFile}};
  for (const auto& [file, where] : archiveFiles_) {
    files.push_back(file);
  }
  std::error_code error;
  if (!std::filesystem::is_directory(root_ / AddonsFolder, error)) {
    return files;
  }
  auto addons = disk_.listFiles(root_ / AddonsFolder);
  if (!addons) {
    return std::unexpected{addons.error()};
  }
  for (std::string& file : *addons) {
    // The archives show as the folders they hold.
    if (file.find('/') == std::string::npos && isZipName(file)) {
      continue;
    }
    files.push_back(std::format("{}/{}", AddonsFolder, file));
  }
  return files;
}

core::Result<std::vector<std::byte>>
UserUiAddonsFileSystem::readFile(const std::filesystem::path& file) const {
  if (isManifest(file)) {
    const auto bytes = bytesOf(manifest_);
    return std::vector<std::byte>{bytes.begin(), bytes.end()};
  }
  const auto inArchive = sourceOf(file);
  if (!inArchive) {
    return std::unexpected{inArchive.error()};
  }
  if (*inArchive != nullptr) {
    const ZipArchive& zip = archives_[(*inArchive)->archive];
    return zip.read(zip.entries()[(*inArchive)->entry]);
  }
  return disk_.readFile(file);
}

core::Result<std::uint64_t>
UserUiAddonsFileSystem::fileSize(const std::filesystem::path& file) const {
  if (isManifest(file)) {
    return manifest_.size();
  }
  const auto inArchive = sourceOf(file);
  if (!inArchive) {
    return std::unexpected{inArchive.error()};
  }
  if (*inArchive != nullptr) {
    return archives_[(*inArchive)->archive].entries()[(*inArchive)->entry].size;
  }
  return disk_.fileSize(file);
}

core::Result<std::unique_ptr<assets::FileReader>>
UserUiAddonsFileSystem::openFile(const std::filesystem::path& file) const {
  // An archive's file is read whole (FileSystem::openFile): its size is bounded (ZipLimits).
  if (const std::string relative = addonFile(file);
      !relative.empty() && archiveFile(relative) == nullptr) {
    return disk_.openFile(file);
  }
  return FileSystem::openFile(file);
}

} // namespace dwe::content
