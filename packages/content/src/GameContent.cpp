#include <AssetsLuaApi.hpp>
#include <CatalogCache.hpp>
#include <ContentTeamPacks.hpp>
#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <DevPackSelection.hpp>
#include <GameContent.hpp>
#include <PackManifest.hpp>
#include <VirtualFileSystem.hpp>

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "folder.hpp"
#include "messages.hpp"

namespace dwe::content {
namespace {

// The folder of the content folder's extra packs, and the stem of the team's game pack.
constexpr std::string_view PacksFolder = "packs";
constexpr std::string_view GamePackName = "game";
// The stem of the second interface's pack, which the game can do without.
constexpr std::string_view SecondUiPackName = "ui_modern";

// A mod that opened, waiting to be mounted.
struct ModCandidate {
  std::filesystem::path path;
  assets::PackLocation location;
  std::string lastError;
};

// The packs of the mods folders: those that opened, the archives they read from, and those that did
// not open.
struct OpenedMods {
  std::vector<ModCandidate> candidates;
  std::vector<std::unique_ptr<assets::PakFileSystem>> archives;
  std::vector<SkippedMod> skipped;
};

// The stack with every mod that mounts on it, and the mods that do not.
struct ModMounting {
  std::vector<assets::PackLocation> stack;
  std::vector<SkippedMod> skipped;
};

// The packs of a folder of UI packs, each one in place of a pack of its name found already.
core::Result<void> addUiPacks(const assets::FileSystem& disk, const std::filesystem::path& folder,
                              std::vector<assets::FoundPack>& found) {
  if (!isFolder(folder)) {
    return {};
  }
  auto packs = assets::findPacks(disk, folder);
  if (!packs) {
    return std::unexpected{packs.error()};
  }
  for (const assets::FoundPack& pack : packs->packs) {
    std::erase_if(found, [&pack](const assets::FoundPack& other) {
      return other.path.stem() == pack.path.stem();
    });
    found.push_back(pack);
  }
  return {};
}

// Whether a pack is the second interface's and does not open, with a warning when so.
bool damagedSecondUi(const assets::FileSystem& disk, const assets::FoundPack& pack) {
  if (pack.path.stem() != SecondUiPackName) {
    return false;
  }
  const auto opening = assets::openPacks(disk, std::span{&pack, 1}, assets::PackOrigin::Engine);
  if (!opening) {
    core::logWarning("{}",
                     core::formatMessage(messages::UnreadableUiPack, opening.error().message));
  }
  return !opening;
}

// The game's own packs: the content folder, its packs/ folder, and the team's and the UI's packs
// when there is no game pack.
core::Result<std::vector<assets::FoundPack>> findGamePacks(const assets::FileSystem& disk,
                                                           const std::filesystem::path& content) {
  std::vector<std::filesystem::path> folders{content};
  std::error_code error;
  if (std::filesystem::is_directory(content / PacksFolder, error)) {
    folders.push_back(content / PacksFolder);
  }
  std::vector<assets::FoundPack> found;
  const auto add = [&](const std::filesystem::path& folder,
                       bool archivesOnly = false) -> core::Result<void> {
    auto packs = assets::findPacks(disk, folder);
    if (!packs) {
      return std::unexpected{packs.error()};
    }
    for (const assets::FoundPack& pack : packs->packs) {
      if (archivesOnly && pack.path.extension() != assets::PakExtension) {
        core::logWarning("{}",
                         core::formatMessage(messages::LooseTeamPack, assets::pathText(pack.path)));
        continue;
      }
      if (damagedSecondUi(disk, pack)) {
        continue;
      }
      found.push_back(pack);
    }
    return {};
  };
  for (const std::filesystem::path& folder : folders) {
    if (auto added = add(folder); !added) {
      return std::unexpected{added.error()};
    }
  }
  // The game pack lives in the team's packs (a package's packs/ folder, or the source tree's
  // packages/content/packs); a content folder made by extraction alone has only the base pack.
  const bool hasGamePack = std::ranges::any_of(
      found, [](const assets::FoundPack& pack) { return pack.path.stem() == GamePackName; });
  if (!hasGamePack) {
#ifdef DWE_PACKAGE
    constexpr bool ArchivesOnly = true;
#else
    constexpr bool ArchivesOnly = false;
#endif
    if (auto added = add(teamPacksFolder(), ArchivesOnly); !added) {
      return std::unexpected{added.error()};
    }
  }
  // The UI's packs come with the team's packs of the source tree; a folder given to the game comes
  // over any content folder.
  if (const auto ui = hasGamePack ? givenUiPacksFolder() : uiPacksFolder()) {
    if (auto added = addUiPacks(disk, *ui, found); !added) {
      return std::unexpected{added.error()};
    }
  }
  return found;
}

// A mod that mounted without `api` because it brings no Lua (assets::mayLeaveOutApi).
bool dataOnlyWithoutApi(const assets::MountedPack& pack, std::span<const std::string> scripted) {
  return pack.origin == assets::PackOrigin::Mod && assets::mayLeaveOutApi(pack, scripted);
}

// Whether every mod of a stack declares a mod layer and every pack a Lua API the engine has. The
// manifests are the ones the stack mounted, so a pack is checked as it is used.
core::Result<void> checkMountedPacks(const assets::VirtualFileSystem& files) {
  const std::vector<std::string> scripted = assets::packsWithLua(files);
  for (const assets::MountedPack& pack : files.packs()) {
    if (pack.origin == assets::PackOrigin::Mod) {
      if (auto layer = assets::checkModLayer(pack.manifest); !layer) {
        return layer;
      }
    }
    if (assets::mayLeaveOutApi(pack, scripted)) {
      continue;
    }
    if (auto compatible = assets::checkPackApi(pack.manifest); !compatible) {
      return compatible;
    }
  }
  return {};
}

// Warns once about every mod that mounted without `api` (dataOnlyWithoutApi).
void warnModsWithoutApi(const assets::VirtualFileSystem& files) {
  const std::vector<std::string> scripted = assets::packsWithLua(files);
  for (const assets::MountedPack& pack : files.packs()) {
    if (dataOnlyWithoutApi(pack, scripted)) {
      core::logWarning("{}", core::formatMessage(messages::ModWithoutApi, pack.manifest.id));
    }
  }
}

// Mounts a stack and checks its packs' layers and Lua APIs, then runs the mods' check on it.
core::Result<assets::VirtualFileSystem>
mountChecked(std::span<const assets::PackLocation> locations, const ModCheck& modCheck = {}) {
  auto files = assets::VirtualFileSystem::mount(locations);
  if (!files) {
    return std::unexpected{files.error()};
  }
  if (auto compatible = checkMountedPacks(*files); !compatible) {
    return std::unexpected{compatible.error()};
  }
  if (modCheck) {
    if (auto checked = modCheck(*files); !checked) {
      return std::unexpected{checked.error()};
    }
  }
  return files;
}

// The stack with the mods that joined it: the game's own mount serves when none did.
core::Result<assets::VirtualFileSystem> mountWithMods(assets::VirtualFileSystem game,
                                                      std::span<const assets::PackLocation> stack) {
  if (game.packs().size() == stack.size()) {
    return game;
  }
  return mountChecked(stack);
}

// Finds and opens the packs of the mods folders. A folder or archive that cannot be read is
// skipped.
OpenedMods openMods(const assets::FileSystem& disk,
                    std::span<const std::filesystem::path> folders) {
  OpenedMods opened;
  for (const std::filesystem::path& folder : folders) {
    auto packs = assets::findPacks(disk, folder);
    if (!packs) {
      opened.skipped.push_back(SkippedMod{.path = folder, .reason = packs.error().message});
      continue;
    }
    for (const assets::FoundPack& pack : packs->packs) {
      auto opening = assets::openPacks(disk, std::span{&pack, 1}, assets::PackOrigin::Mod);
      if (!opening) {
        opened.skipped.push_back(SkippedMod{.path = pack.path, .reason = opening.error().message});
        continue;
      }
      // Its manifest is read and checked when it is mounted (checkMountedPacks).
      const assets::PackLocation& location = opening->locations.front();
      std::ranges::move(opening->archives, std::back_inserter(opened.archives));
      opened.candidates.push_back(
          ModCandidate{.path = pack.path, .location = location, .lastError = {}});
    }
  }
  return opened;
}

// Adds to the stack every mod that mounts with it, over as many rounds as it takes for mods that
// need other mods. The rest are skipped with the error of their last try. Mounting reads every
// pack's file list, so all the mods are tried at once first: one by one only when that fails. A mod
// that makes the mods' check fail is skipped the same way, so a failing mod turns off only itself.
ModMounting addMountableMods(std::vector<assets::PackLocation> stack,
                             std::vector<ModCandidate> candidates, const ModCheck& modCheck) {
  std::vector<assets::PackLocation> everything = stack;
  std::ranges::transform(candidates, std::back_inserter(everything), &ModCandidate::location);
  if (candidates.empty() || mountChecked(everything, modCheck)) {
    return ModMounting{.stack = std::move(everything), .skipped = {}};
  }
  bool added = true;
  while (added && !candidates.empty()) {
    added = false;
    std::vector<ModCandidate> waiting;
    for (ModCandidate& candidate : candidates) {
      stack.push_back(candidate.location);
      if (auto trial = mountChecked(stack, modCheck); trial) {
        added = true;
      } else {
        stack.pop_back();
        candidate.lastError = trial.error().message;
        waiting.push_back(std::move(candidate));
      }
    }
    candidates = std::move(waiting);
  }
  ModMounting mounting{.stack = std::move(stack), .skipped = {}};
  for (ModCandidate& candidate : candidates) {
    mounting.skipped.push_back(
        SkippedMod{.path = std::move(candidate.path), .reason = std::move(candidate.lastError)});
  }
  return mounting;
}

void logShadowed(std::span<const assets::ShadowedDevPack> shadowed) {
  for (const assets::ShadowedDevPack& pack : shadowed) {
    core::logWarning("{}", core::formatMessage(messages::ShadowedDevPack, pack.id,
                                               assets::pathText(pack.pack),
                                               assets::pathText(pack.winner)));
  }
}

// The game's packs, then the dev ones that their ids pick (selectDevPacks), which fill gaps. The
// mods play no part: one of them cannot change, or break, the game's own stack. A mod with a dev
// pack's id is then refused as a pack mounted twice, as it is without dev assets when it has the id
// of a game pack.
core::Result<std::vector<assets::PackLocation>>
gameStack(std::span<const assets::PackLocation> game, std::span<const assets::PackLocation> dev) {
  std::vector<assets::PackLocation> stack{game.begin(), game.end()};
  if (dev.empty()) {
    return stack;
  }
  auto selection = assets::selectDevPacks(game, dev);
  if (!selection) {
    return std::unexpected{selection.error()};
  }
  logShadowed(selection->shadowed);
  stack.insert(stack.end(), selection->packs.begin(), selection->packs.end());
  return stack;
}

// Where the cooked species catalog goes in the user data (species::CatalogCache).
constexpr std::string_view SpeciesCacheFolder = "cache/species";

// The installed species, one mod candidate per author pack; the folders left out are logged.
void addSpeciesPacks(const species::SpeciesPacks& packs, std::vector<ModCandidate>& candidates) {
  for (const species::SpeciesLeftOut& left : packs.leftOut()) {
    core::logWarning("species {} left out: {}", left.folder, left.reason);
  }
  for (const std::filesystem::path& root : packs.packRoots()) {
    candidates.push_back(
        ModCandidate{.path = root,
                     .location = assets::PackLocation{.fileSystem = &packs.files(),
                                                      .root = root,
                                                      .fillsGaps = false,
                                                      .origin = assets::PackOrigin::Mod},
                     .lastError = {}});
  }
}

// The player's species folder, when there is one, then the species/ folders of the mods packs that
// are folders, each with its pack's id. A pack whose manifest does not read carries none: it is
// left out when it mounts.
std::vector<species::SpeciesSource> speciesSources(const std::filesystem::path& species,
                                                   std::span<const ModCandidate> candidates) {
  std::vector<species::SpeciesSource> sources;
  if (!species.empty()) {
    sources.push_back({.folder = species});
  }
  for (const ModCandidate& candidate : candidates) {
    const std::filesystem::path folder = candidate.location.root / assets::PackSpeciesFolder;
    std::error_code error;
    if (!std::filesystem::is_directory(folder, error)) {
      continue;
    }
    if (auto manifest = assets::readPackManifest(candidate.location)) {
      sources.push_back({.folder = folder, .pack = std::move(manifest->id)});
    }
  }
  return sources;
}

} // namespace

core::Result<std::unique_ptr<GameContent>>
GameContent::mount(const std::filesystem::path& content,
                   std::span<const std::filesystem::path> mods,
                   const assets::DevAssetSources& devAssets, const std::filesystem::path& userData,
                   const std::filesystem::path& species, const ModCheck& modCheck) {
  std::unique_ptr<GameContent> mounted{new GameContent};
  auto found = findGamePacks(mounted->listed_, content);
  if (!found) {
    return std::unexpected{found.error()};
  }
  const std::size_t gameCount = found->size();
  auto dev = assets::findDevPacks(mounted->listed_, devAssets.extractedContent);
  if (!dev) {
    return std::unexpected{dev.error()};
  }
  found->insert(found->end(), dev->begin(), dev->end());
  if (found->empty()) {
    return core::fail(core::formatMessage(messages::NoPacks, assets::pathText(content)));
  }
  // The content folder, the team's packs and the dev assets are the engine's own; the mods are not
  // (openMods).
  auto opened = assets::openPacks(mounted->listed_, *found, assets::PackOrigin::Engine,
                                  assets::SpeciesTables::Leave);
  if (!opened) {
    return std::unexpected{opened.error()};
  }
  mounted->packs_ = std::move(*opened);
  OpenedMods modPacks = openMods(mounted->listed_, mods);
  const std::vector<species::SpeciesSource> sources = speciesSources(species, modPacks.candidates);
  if (!userData.empty()) {
    mounted->userUi_ = std::make_unique<UserUiAddonsFileSystem>(userData);
    for (const LeftOutUiAddonArchive& archive : mounted->userUi_->leftOutArchives()) {
      if (archive.shadowed) {
        core::logWarning(messages::ZipShadowed, archive.reason);
      }
    }
    if (mounted->userUi_->hasAddons()) {
      modPacks.candidates.push_back(
          ModCandidate{.path = userData,
                       .location = assets::PackLocation{.fileSystem = mounted->userUi_.get(),
                                                        .root = userData,
                                                        .fillsGaps = false,
                                                        .origin = assets::PackOrigin::Mod},
                       .lastError = {}});
    }
  }
  if (!sources.empty()) {
    mounted->species_ = std::make_unique<species::SpeciesPacks>(sources);
    addSpeciesPacks(*mounted->species_, modPacks.candidates);
  }
  std::ranges::move(modPacks.archives, std::back_inserter(mounted->packs_.archives));
  const std::span<const assets::PackLocation> locations = mounted->packs_.locations;
  auto game = gameStack(locations.first(gameCount), locations.subspan(gameCount));
  if (!game) {
    return std::unexpected{game.error()};
  }
  // The disc species' tables, made from their folders (cooked once per catalog in the user data).
  const assets::CatalogCache cache{userData.empty()
                                       ? std::filesystem::path{}
                                       : userData / std::filesystem::path{SpeciesCacheFolder}};
  if (auto catalog = assets::addCatalogPack(*game, cache); !catalog) {
    return std::unexpected{catalog.error()};
  }
  // The game's own packs, with the dev packs that fill their gaps, must mount on their own: a mod
  // cannot fix them.
  auto checked = mountChecked(*game);
  if (!checked) {
    return std::unexpected{checked.error()};
  }
  ModMounting mounting =
      addMountableMods(std::move(*game), std::move(modPacks.candidates), modCheck);
  mounted->skippedMods_ = std::move(modPacks.skipped);
  std::ranges::move(mounting.skipped, std::back_inserter(mounted->skippedMods_));
  auto files = mountWithMods(std::move(*checked), mounting.stack);
  if (!files) {
    return std::unexpected{files.error()};
  }
  mounted->packs_.locations = std::move(mounting.stack);
  mounted->files_ = std::make_unique<assets::VirtualFileSystem>(std::move(*files));
  mounted->logStack();
  warnModsWithoutApi(*mounted->files_);
  return mounted;
}

std::vector<std::filesystem::path> GameContent::devPacks() const {
  std::vector<std::filesystem::path> roots;
  for (const assets::MountedPack& pack : files_->packs()) {
    if (pack.fillsGaps) {
      roots.push_back(pack.root);
    }
  }
  return roots;
}

void GameContent::logStack() const {
  for (const assets::MountedPack& pack : files_->packs()) {
    core::logInfo("{}", core::formatMessage(
                            pack.fillsGaps ? messages::MountedDevPack : messages::MountedPack,
                            pack.manifest.id, assets::formatVersion(pack.manifest.version),
                            assets::layerName(pack.manifest.layer), assets::pathText(pack.root)));
  }
  for (const assets::AssetId& id : files_->overriddenIds()) {
    const assets::AssetSource* source = files_->resolve(id);
    core::logInfo("{}", core::formatMessage(messages::OverriddenId, id.str(),
                                            source != nullptr ? std::string_view{source->packId}
                                                              : messages::UnknownPack));
  }
  for (const SkippedMod& mod : skippedMods_) {
    core::logError(
        "{}", core::formatMessage(messages::ModSkipped, assets::pathText(mod.path), mod.reason));
  }
}

} // namespace dwe::content
