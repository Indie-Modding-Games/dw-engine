#include <dwe/assets/extractor_version.hpp>
#include <dwe/assets/file_system.hpp>
#include <dwe/assets/pak.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/content/cue_sheet.hpp>
#include <dwe/content/disc_install.hpp>
#include <dwe/core/log.hpp>
#include <dwe/core/yaml.hpp>
#include <dwe/platform/process.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <format>
#include <fstream>
#include <iterator>
#include <ranges>
#include <span>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "folder.hpp"
#include "text.hpp"

namespace dwe::content {
namespace {

// What dwx identify and extract are run with.
constexpr std::string_view IdentifyCommand = "identify";
constexpr std::string_view ExtractCommand = "extract";
constexpr std::string_view CookPakCommand = "cook-pak";
constexpr std::string_view OutOption = "--out";
constexpr std::string_view ShortOutOption = "-o";
constexpr std::string_view ProgressOption = "--progress";
constexpr std::string_view ProgressPrefix = "progress ";
constexpr std::string_view DwxErrorPrefix = "dwx: ";
// dwx identify's exit codes (dwx.hpp): known and supported, unknown, unreadable, another region's.
constexpr int IdentifySupported = 0;
constexpr int IdentifyUnknown = 1;
constexpr int IdentifyOtherVersion = 3;
// The share of the whole install's percent that the extraction takes; the cook into base.pak, most
// of the time, takes the rest.
constexpr int ExtractShare = 20;
constexpr int WholePercent = 100;
// Where a pack that an install replaces goes before it is removed, in the partial folder: renamed
// away in one step, so the game never mounts half of it.
constexpr std::string_view RetiredSuffix = ".retired";
// The folder dwx cook-pak cooks in, beside the archive it writes.
constexpr std::string_view CookedFolderSuffix = ".cook";
// The keys of the install record.
constexpr std::string_view RecordVersionKey = "extractor_version";
constexpr std::string_view RecordImageKey = "disc_image";
constexpr std::string_view RecordComment =
    "# Written by the game when it read the player's disc; another extractor version reads it "
    "again.\n";

std::string_view problemName(InstallProblem problem) {
  switch (problem) {
  case InstallProblem::MissingFile:
    return "a file is missing";
  case InstallProblem::CannotRead:
    return "not a readable disc image";
  case InstallProblem::NotTheGame:
    return "not a known release of the game";
  case InstallProblem::OtherRegion:
    return "another region's release";
  case InstallProblem::ExtractFailed:
    return "the extraction failed";
  case InstallProblem::NoTool:
    return "dwx cannot run";
  case InstallProblem::CueNeedsBin:
    return "a CUE sheet was picked instead of its .bin";
  case InstallProblem::None:
    break;
  }
  return "stopped";
}

// The other form of a pack in a content folder: the archive of a folder pack, the folder of an
// archive.
std::filesystem::path otherForm(const std::filesystem::path& pack) {
  if (pack.extension() == assets::PakExtension) {
    return pack.parent_path() / pack.stem();
  }
  std::filesystem::path archive = pack;
  archive += assets::PakExtension;
  return archive;
}

// Moves a pack out of the content folder into the partial folder, in one step, then removes it.
core::Result<void> retire(const std::filesystem::path& pack, const std::filesystem::path& partial) {
  std::error_code error;
  if (!std::filesystem::exists(pack, error)) {
    return {};
  }
  std::filesystem::path retired = partial / pack.filename();
  retired += RetiredSuffix;
  std::filesystem::remove_all(retired, error);
  std::filesystem::rename(pack, retired, error);
  if (error) {
    return core::fail(std::format("{}: {}", assets::pathText(pack), error.message()));
  }
  std::filesystem::remove_all(retired, error);
  return {};
}

// Moves each pack of the partial folder into the content folder. It replaces the installed pack of
// the same name, which goes only once the new one is in place, and then the other form of it (the
// base folder of an older install, when base.pak comes): until then the game mounts the old one
// whole. Anything else in the content folder stays.
core::Result<void> installPacks(const std::filesystem::path& partial,
                                const std::filesystem::path& content) {
  std::error_code error;
  std::filesystem::create_directories(content, error);
  if (error) {
    return core::fail(error.message());
  }
  std::vector<std::filesystem::path> packs;
  // Only packs: an archive, or a folder with its manifest and a name without a dot, never what dwx
  // cook-pak (base.pak.cook) or retire() (*.retired) leave beside them.
  for (const auto& entry : std::filesystem::directory_iterator{partial, error}) {
    const std::filesystem::path& path = entry.path();
    std::error_code kind;
    const bool archive =
        path.extension() == assets::PakExtension && std::filesystem::is_regular_file(path, kind);
    const bool folder =
        !path.has_extension() && std::filesystem::is_regular_file(path / "pack.yaml", kind);
    if (archive || folder) {
      packs.push_back(path);
    }
  }
  if (error) {
    return core::fail(error.message());
  }
  for (const std::filesystem::path& pack : packs) {
    const std::filesystem::path target = content / pack.filename();
    if (isFolder(target)) {
      if (auto retired = retire(target, partial); !retired) {
        return retired;
      }
    }
    std::filesystem::rename(pack, target, error);
    if (error) {
      return core::fail(std::format("{}: {}", assets::pathText(target), error.message()));
    }
    if (auto retired = retire(otherForm(target), partial); !retired) {
      return retired;
    }
  }
  return {};
}

} // namespace

bool hasBasePack(const std::filesystem::path& content) {
  std::error_code error;
  return std::filesystem::is_regular_file(content / BasePackArchiveName, error) ||
         std::filesystem::is_regular_file(content / BasePackFolderName / "pack.yaml", error);
}

std::filesystem::path defaultContentFolder(const std::optional<std::filesystem::path>& userData) {
  const std::filesystem::path local{InstalledContentFolderName};
  if (hasBasePack(local) || !userData) {
    return local;
  }
  return *userData / InstalledContentFolderName;
}

std::optional<InstallRecord> readInstallRecord(const std::filesystem::path& content) {
  std::ifstream stream{content / InstallRecordFileName, std::ios::binary};
  if (!stream) {
    return std::nullopt;
  }
  const std::string text{std::istreambuf_iterator<char>{stream}, {}};
  const auto tree = core::parseYaml(text);
  if (!tree || !tree->isMapping()) {
    return std::nullopt;
  }
  const core::YamlNode* version = tree->find(RecordVersionKey);
  if (version == nullptr || !version->isScalar()) {
    return std::nullopt;
  }
  InstallRecord record;
  const std::string& digits = version->text();
  const auto [end, error] =
      std::from_chars(digits.data(), digits.data() + digits.size(), record.extractorVersion);
  if (error != std::errc{} || end != digits.data() + digits.size()) {
    return std::nullopt;
  }
  if (const core::YamlNode* image = tree->find(RecordImageKey);
      image != nullptr && image->isScalar()) {
    const std::string& path = image->text();
    record.image = std::filesystem::path{std::u8string{path.begin(), path.end()}};
  }
  return record;
}

core::Result<void> writeInstallRecord(const std::filesystem::path& content,
                                      const InstallRecord& record) {
  core::YamlNode root = core::YamlNode::mapping();
  root.set(std::string{RecordVersionKey},
           core::YamlNode::scalar(std::to_string(record.extractorVersion)));
  root.set(
      std::string{RecordImageKey},
      core::YamlNode::scalar(assets::pathText(record.image), core::YamlNode::ScalarStyle::Quoted));
  auto yaml = core::emitYaml(root);
  if (!yaml) {
    return std::unexpected{yaml.error()};
  }
  const std::filesystem::path file = content / InstallRecordFileName;
  std::ofstream stream{file, std::ios::binary | std::ios::trunc};
  stream << RecordComment << *yaml;
  if (!stream.flush()) {
    return core::fail(std::format("cannot write {}", assets::pathText(file)));
  }
  return {};
}

bool installIsOutdated(const std::filesystem::path& content) {
  if (!hasBasePack(content)) {
    return false;
  }
  const auto record = readInstallRecord(content);
  return !record || record->extractorVersion != assets::ExtractorVersion;
}

std::optional<ExtractProgressLine> parseProgressLine(std::string_view line) {
  if (!line.starts_with(ProgressPrefix)) {
    return std::nullopt;
  }
  line.remove_prefix(ProgressPrefix.size());
  ExtractProgressLine progress;
  const auto [end, error] =
      std::from_chars(line.data(), line.data() + line.size(), progress.percent);
  if (error != std::errc{} || end == line.data() + line.size() || *end != ' ' ||
      progress.percent < 0 || progress.percent > 100) {
    return std::nullopt;
  }
  progress.step = trimmed(std::string_view{end + 1, line.data() + line.size()});
  if (progress.step.empty()) {
    return std::nullopt;
  }
  return progress;
}

std::string dwxError(std::span<const std::string> lines) {
  for (const std::string& line : std::views::reverse(lines)) {
    if (line.starts_with(DwxErrorPrefix)) {
      return line.substr(DwxErrorPrefix.size());
    }
  }
  return {};
}

DiscInstall DiscInstall::start(const std::filesystem::path& image,
                               const std::filesystem::path& userData,
                               const std::filesystem::path& dwx) {
  DiscInstall install;
  install.image_ = image;
  install.dwx_ = dwx;
  install.content_ = userData / InstalledContentFolderName;
  install.partial_ = userData / PartialContentFolderName;
  install.stage_ = Stage::Identifying;
  std::error_code error;
  if (!std::filesystem::is_regular_file(image, error)) {
    install.fail(InstallProblem::MissingFile, assets::pathText(image));
    return install;
  }
  if (const auto missing = missingCueFiles(image); !missing.empty()) {
    install.fail(InstallProblem::MissingFile, missing.front());
    return install;
  }
  core::logInfo("first run: identifying {}", assets::pathText(image));
  const std::array<std::string, 3> command{assets::pathText(dwx), std::string{IdentifyCommand},
                                           assets::pathText(image)};
  auto process = platform::ChildProcess::start(command);
  if (!process) {
    install.fail(InstallProblem::NoTool, process.error().message);
    return install;
  }
  install.process_ = std::move(*process);
  return install;
}

DiscInstall DiscInstall::failed(InstallProblem problem, std::string detail) {
  DiscInstall install;
  install.fail(problem, std::move(detail));
  return install;
}

DiscInstall::~DiscInstall() {
  if (stage_ == Stage::Identifying || stage_ == Stage::Extracting) {
    cancel();
  }
}

void DiscInstall::fail(InstallProblem problem, std::string detail) {
  stage_ = Stage::Failed;
  problem_ = problem;
  detail_ = std::move(detail);
  core::logWarning("first run: the disc was not installed: {}{}", problemName(problem),
                   detail_.empty() ? std::string{} : std::format(" ({})", detail_));
}

void DiscInstall::update() {
  if (!process_) {
    return;
  }
  for (std::string& line : process_->readLines()) {
    core::logInfo("dwx: {}", line);
    if (const auto progress = parseProgressLine(line)) {
      percent_ = cooking_ ? ExtractShare +
                                (progress->percent * (WholePercent - ExtractShare) / WholePercent)
                          : progress->percent * ExtractShare / WholePercent;
      step_ = progress->step;
    }
    output_.push_back(std::move(line));
  }
  const std::optional<int> code = process_->exitCode();
  if (!code) {
    return;
  }
  process_.reset();
  if (stage_ == Stage::Identifying) {
    finishIdentify(*code);
  } else if (stage_ == Stage::Extracting && cooking_) {
    finishCooking(*code);
  } else if (stage_ == Stage::Extracting) {
    finishExtraction(*code);
  }
}

void DiscInstall::finishIdentify(int exitCode) {
  // "supported us", "other-version eu", "unknown -".
  std::string said;
  for (const std::string& line : output_) {
    if (line.starts_with("supported ") || line.starts_with("other-version ") ||
        line.starts_with("unknown ")) {
      said = line;
    }
  }
  if (const auto space = said.find(' '); space != std::string::npos) {
    version_ = said.substr(space + 1);
  }
  switch (exitCode) {
  case IdentifySupported:
    startExtraction();
    return;
  case IdentifyUnknown:
    fail(InstallProblem::NotTheGame, {});
    return;
  case IdentifyOtherVersion:
    fail(InstallProblem::OtherRegion, version_);
    return;
  default:
    fail(InstallProblem::CannotRead, dwxError(output_));
    return;
  }
}

void DiscInstall::startExtraction() {
  output_.clear();
  removePartial();
  stage_ = Stage::Extracting;
  percent_ = 0;
  step_ = "read";
  core::logInfo("first run: extracting {} into {}", assets::pathText(image_),
                assets::pathText(partial_));
  const std::array<std::string, 5> arguments{std::string{ExtractCommand}, std::string{OutOption},
                                             assets::pathText(partial_ / BasePackFolderName),
                                             std::string{ProgressOption}, assets::pathText(image_)};
  startDwx(arguments);
}

void DiscInstall::startDwx(std::span<const std::string> arguments) {
  std::vector<std::string> command{assets::pathText(dwx_)};
  command.insert(command.end(), arguments.begin(), arguments.end());
  auto process = platform::ChildProcess::start(command);
  if (!process) {
    removePartial();
    fail(InstallProblem::NoTool, process.error().message);
    return;
  }
  process_ = std::move(*process);
}

void DiscInstall::finishExtraction(int exitCode) {
  if (exitCode != 0) {
    removePartial();
    fail(InstallProblem::ExtractFailed, dwxError(output_));
    return;
  }
  startCooking();
}

void DiscInstall::startCooking() {
  output_.clear();
  cooking_ = true;
  percent_ = ExtractShare;
  step_ = "cook";
  core::logInfo("first run: cooking the base pack into {}",
                assets::pathText(partial_ / BasePackArchiveName));
  const std::array<std::string, 5> arguments{
      std::string{CookPakCommand}, assets::pathText(partial_ / BasePackFolderName),
      std::string{ShortOutOption}, assets::pathText(partial_ / BasePackArchiveName),
      std::string{ProgressOption}};
  startDwx(arguments);
}

void DiscInstall::finishCooking(int exitCode) {
  cooking_ = false;
  if (exitCode != 0) {
    removePartial();
    fail(InstallProblem::ExtractFailed, dwxError(output_));
    return;
  }
  // base.pak holds the whole base pack now: the loose folder it was cooked from goes, with the
  // cooked folder in case dwx cook-pak could not remove it.
  std::error_code error;
  std::filesystem::remove_all(partial_ / BasePackFolderName, error);
  std::filesystem::path cooked = partial_ / BasePackArchiveName;
  cooked += CookedFolderSuffix;
  std::filesystem::remove_all(cooked, error);
  if (auto installed = installPacks(partial_, content_); !installed) {
    removePartial();
    fail(InstallProblem::ExtractFailed, installed.error().message);
    return;
  }
  removePartial();
  if (!hasBasePack(content_)) {
    fail(InstallProblem::ExtractFailed, dwxError(output_));
    return;
  }
  // Without its record the next start would read the disc again: a failure here is only logged.
  std::error_code absolute;
  std::filesystem::path image = std::filesystem::absolute(image_, absolute);
  if (absolute) {
    image = image_;
  }
  if (auto recorded = writeInstallRecord(
          content_, {.extractorVersion = assets::ExtractorVersion, .image = image});
      !recorded) {
    core::logWarning("first run: {}", recorded.error().message);
  }
  percent_ = 100;
  step_ = "done";
  stage_ = Stage::Finished;
  core::logInfo("first run: the disc is installed in {}", assets::pathText(content_));
}

void DiscInstall::cancel() {
  if (process_) {
    process_->kill();
    process_.reset();
  }
  if (stage_ == Stage::Extracting) {
    removePartial();
  }
  if (stage_ == Stage::Identifying || stage_ == Stage::Extracting) {
    stage_ = Stage::Failed;
    problem_ = InstallProblem::None;
  }
  cooking_ = false;
}

void DiscInstall::removePartial() {
  if (partial_.empty()) {
    return;
  }
  std::error_code error;
  std::filesystem::remove_all(partial_, error);
}

} // namespace dwe::content
