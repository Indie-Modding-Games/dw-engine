#include "install/InstallPipeline.hpp"

#include <AssetsExtractorVersion.hpp>
#include <CoreLog.hpp>
#include <FileSystem.hpp>

#include <array>
#include <format>
#include <system_error>
#include <utility>

#include "disc_image/ContentCueSheet.hpp"
#include "install/PackInstall.hpp"

namespace dwe::content {
namespace {

// What dwx identify and extract are run with.
constexpr std::string_view IdentifyCommand = "identify";
constexpr std::string_view InstallExtractCommand = "extract";
constexpr std::string_view CookPakCommand = "cook-pak";
constexpr std::string_view OutOption = "--out";
constexpr std::string_view ShortOutOption = "-o";
constexpr std::string_view ProgressOption = "--progress";
// dwx identify's exit codes (dwx.hpp): known and supported, unknown, unreadable, another region's.
constexpr int IdentifySupported = 0;
constexpr int IdentifyUnknown = 1;
constexpr int IdentifyOtherVersion = 3;
// The share of the whole install's percent that the extraction takes; the cook into base.pak, most
// of the time, takes the rest.
constexpr int ExtractShare = 20;
constexpr int WholePercent = 100;
// The folder dwx cook-pak cooks in, beside the archive it writes.
constexpr std::string_view CookedFolderSuffix = ".cook";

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

} // namespace

InstallPipeline::InstallPipeline(InstallFolders folders, std::filesystem::path dwx)
    : folders_{std::move(folders)}, dwx_{std::move(dwx)} {}

InstallPipeline::~InstallPipeline() {
  if (status_.stage == InstallStage::Identifying || status_.stage == InstallStage::Extracting) {
    cancel();
  }
}

void InstallPipeline::identify() {
  const std::filesystem::path& image = folders_.image;
  status_.stage = InstallStage::Identifying;
  std::error_code error;
  if (!std::filesystem::is_regular_file(image, error)) {
    fail(InstallProblem::MissingFile, assets::pathText(image));
    return;
  }
  if (const auto missing = missingCueFiles(image); !missing.empty()) {
    fail(InstallProblem::MissingFile, missing.front());
    return;
  }
  core::logInfo("first run: identifying {}", assets::pathText(image));
  const std::array<std::string, 2> arguments{std::string{IdentifyCommand}, assets::pathText(image)};
  if (auto started = dwx_.start(arguments); !started) {
    fail(InstallProblem::NoTool, started.error().message);
  }
}

void InstallPipeline::fail(InstallProblem problem, std::string detail) {
  status_.stage = InstallStage::Failed;
  status_.problem = problem;
  status_.detail = std::move(detail);
  core::logWarning("first run: the disc was not installed: {}{}", problemName(problem),
                   status_.detail.empty() ? std::string{} : std::format(" ({})", status_.detail));
}

void InstallPipeline::update() {
  if (!dwx_.running()) {
    return;
  }
  for (const std::string& line : dwx_.readLines()) {
    core::logInfo("dwx: {}", line);
    if (const auto progress = parseProgressLine(line)) {
      status_.percent =
          status_.cooking
              ? ExtractShare + (progress->percent * (WholePercent - ExtractShare) / WholePercent)
              : progress->percent * ExtractShare / WholePercent;
      status_.step = progress->step;
    }
  }
  const std::optional<int> code = dwx_.finished();
  if (!code) {
    return;
  }
  if (status_.stage == InstallStage::Identifying) {
    finishIdentify(*code);
  } else if (status_.stage == InstallStage::Extracting && status_.cooking) {
    finishCooking(*code);
  } else if (status_.stage == InstallStage::Extracting) {
    finishExtraction(*code);
  }
}

void InstallPipeline::finishIdentify(int exitCode) {
  // "supported us", "other-version eu", "unknown -"; the card game's disc adds a third word,
  // "supported us duel", and is never installed as the base game.
  std::string said;
  for (const std::string& line : dwx_.output()) {
    if (line.starts_with("supported ") || line.starts_with("other-version ") ||
        line.starts_with("unknown ")) {
      said = line;
    }
  }
  if (const auto space = said.find(' '); space != std::string::npos) {
    status_.version = said.substr(space + 1);
  }
  if (const auto space = status_.version.find(' '); space != std::string::npos) {
    status_.version.resize(space);
    fail(InstallProblem::NotTheGame, {});
    return;
  }
  switch (exitCode) {
  case IdentifySupported:
    startExtraction();
    return;
  case IdentifyUnknown:
    fail(InstallProblem::NotTheGame, {});
    return;
  case IdentifyOtherVersion:
    fail(InstallProblem::OtherRegion, status_.version);
    return;
  default:
    fail(InstallProblem::CannotRead, dwxError(dwx_.output()));
    return;
  }
}

void InstallPipeline::startExtraction() {
  removePartial();
  status_.stage = InstallStage::Extracting;
  status_.percent = 0;
  status_.step = "read";
  core::logInfo("first run: extracting {} into {}", assets::pathText(folders_.image),
                assets::pathText(folders_.partial));
  const std::array<std::string, 5> arguments{
      std::string{InstallExtractCommand}, std::string{OutOption},
      assets::pathText(folders_.partial / BasePackFolderName), std::string{ProgressOption},
      assets::pathText(folders_.image)};
  startDwx(arguments);
}

void InstallPipeline::startDwx(std::span<const std::string> arguments) {
  if (auto started = dwx_.start(arguments); !started) {
    removePartial();
    fail(InstallProblem::NoTool, started.error().message);
  }
}

void InstallPipeline::finishExtraction(int exitCode) {
  if (exitCode != 0) {
    removePartial();
    fail(InstallProblem::ExtractFailed, dwxError(dwx_.output()));
    return;
  }
  startCooking();
}

void InstallPipeline::startCooking() {
  status_.cooking = true;
  status_.percent = ExtractShare;
  status_.step = "cook";
  core::logInfo("first run: cooking the base pack into {}",
                assets::pathText(folders_.partial / BasePackArchiveName));
  const std::array<std::string, 5> arguments{
      std::string{CookPakCommand}, assets::pathText(folders_.partial / BasePackFolderName),
      std::string{ShortOutOption}, assets::pathText(folders_.partial / BasePackArchiveName),
      std::string{ProgressOption}};
  startDwx(arguments);
}

void InstallPipeline::finishCooking(int exitCode) {
  status_.cooking = false;
  if (exitCode != 0) {
    removePartial();
    fail(InstallProblem::ExtractFailed, dwxError(dwx_.output()));
    return;
  }
  // base.pak holds the whole base pack now: the loose folder it was cooked from goes, with the
  // cooked folder in case dwx cook-pak could not remove it.
  std::error_code error;
  std::filesystem::remove_all(folders_.partial / BasePackFolderName, error);
  std::filesystem::path cooked = folders_.partial / BasePackArchiveName;
  cooked += CookedFolderSuffix;
  std::filesystem::remove_all(cooked, error);
  if (auto installed = installPacks(folders_.partial, folders_.content); !installed) {
    removePartial();
    fail(InstallProblem::ExtractFailed, installed.error().message);
    return;
  }
  removePartial();
  if (!hasBasePack(folders_.content)) {
    fail(InstallProblem::ExtractFailed, dwxError(dwx_.output()));
    return;
  }
  // Without its record the next start would read the disc again: a failure here is only logged.
  std::error_code absolute;
  std::filesystem::path image = std::filesystem::absolute(folders_.image, absolute);
  if (absolute) {
    image = folders_.image;
  }
  if (auto recorded = writeInstallRecord(
          folders_.content, {.extractorVersion = assets::ExtractorVersion, .image = image});
      !recorded) {
    core::logWarning("first run: {}", recorded.error().message);
  }
  status_.percent = 100;
  status_.step = "done";
  status_.stage = InstallStage::Finished;
  core::logInfo("first run: the disc is installed in {}", assets::pathText(folders_.content));
}

void InstallPipeline::cancel() {
  dwx_.kill();
  if (status_.stage == InstallStage::Extracting) {
    removePartial();
  }
  if (status_.stage == InstallStage::Identifying || status_.stage == InstallStage::Extracting) {
    status_.stage = InstallStage::Failed;
    status_.problem = InstallProblem::None;
  }
  status_.cooking = false;
}

void InstallPipeline::removePartial() {
  if (folders_.partial.empty()) {
    return;
  }
  std::error_code error;
  std::filesystem::remove_all(folders_.partial, error);
}

} // namespace dwe::content
