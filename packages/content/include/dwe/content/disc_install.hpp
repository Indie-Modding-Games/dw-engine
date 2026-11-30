#pragma once

#include <dwe/content/picked_image.hpp>
#include <dwe/content/team_packs.hpp>
#include <dwe/core/error.hpp>
#include <dwe/platform/process.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// The player's own content: the game's first start reads the player's disc image with dwx into the
// user's data folder, and every later start mounts that folder (docs/guides/beta-linux.md).
namespace dwe::content {

// The folder of the user's data that holds the content extracted from the player's disc.
inline constexpr std::string_view InstalledContentFolderName = "content";
// Where an extraction writes before its packs move into the installed content folder, so a stopped
// one never leaves half a pack where the game mounts it.
inline constexpr std::string_view PartialContentFolderName = "content.partial";
// The folder of the user's data where stagePickedImage copies a picked image.
inline constexpr std::string_view StagedImagesFolderName = "disc-import";
// The base pack's folder in a content folder, as dwx extract writes it (a developer's content).
inline constexpr std::string_view BasePackFolderName = "base";
// The base pack's archive in a content folder, as an install leaves it: dwx cook-pak cooks the
// extracted folder into it (ADR 0017). A folder of the same name hides it (assets::findPacks).
inline constexpr std::string_view BasePackArchiveName = "base.pak";
// The record an install leaves in the installed content folder (InstallRecord).
inline constexpr std::string_view InstallRecordFileName = "install.yaml";

// What the installed content was read from: the extractor version of the dwx that wrote it
// (assets::ExtractorVersion) and the player's disc image, so a game with another version reads the
// same disc again without asking where it is.
struct InstallRecord {
  int extractorVersion = 0;
  std::filesystem::path image;
};

// The record of a content folder; nothing when it has none or it cannot be read.
[[nodiscard]] std::optional<InstallRecord> readInstallRecord(const std::filesystem::path& content);
// Writes the record of a content folder.
core::Result<void> writeInstallRecord(const std::filesystem::path& content,
                                      const InstallRecord& record);
// Whether an installed content folder must be read from the disc again: it has a base pack, but no
// record (an install older than the record) or one of another extractor version. The player's saves
// and settings are not in it, so reading again never touches them.
[[nodiscard]] bool installIsOutdated(const std::filesystem::path& content);

// Whether a content folder has the base pack: the archive an install leaves (base.pak) or the
// folder that dwx extract writes (base/pack.yaml).
[[nodiscard]] bool hasBasePack(const std::filesystem::path& content);

// The content folder the game mounts when --content is not given: a ./content with a base pack, as
// dwx extract writes it by default (development), else the installed one in the user's data
// folder; ./content when there is neither.
[[nodiscard]] std::filesystem::path
defaultContentFolder(const std::optional<std::filesystem::path>& userData);

// A line of dwx extract --progress: "progress <percent> <step>".
struct ExtractProgressLine {
  int percent = 0;
  std::string step;
};
[[nodiscard]] std::optional<ExtractProgressLine> parseProgressLine(std::string_view line);

// What went wrong while installing a disc, for the player's message.
enum class InstallProblem : std::uint8_t {
  None,
  // The image, or a file its CUE sheet names, is not there.
  MissingFile,
  // dwx cannot read it as a disc image.
  CannotRead,
  // It is a disc image, but of no known release of the game.
  NotTheGame,
  // A known release of another region, whose tables the extractor does not know.
  OtherRegion,
  // The extraction itself failed (or the packs could not be moved into place).
  ExtractFailed,
  // dwx is not next to the game, or there is no user data folder.
  NoTool,
  // A CUE sheet was picked where only one file can be read: the player must pick its .bin.
  CueNeedsBin,
};

// Installs the player's disc into the installed content folder: dwx identify, then dwx extract
// --progress into the partial folder, then dwx cook-pak --progress cooks the extracted base pack
// into base.pak there, and the packs move into place: base.pak, which replaces a base folder of an
// older install, and the others as dwx extract wrote them. update() moves it on without ever
// waiting, so a screen can show its progress every frame.
class DiscInstall {
public:
  enum class Stage : std::uint8_t { Identifying, Extracting, Finished, Failed };

  // Starts with the image. userData is the user's data folder; dwx is the tool to run.
  static DiscInstall start(const std::filesystem::path& image,
                           const std::filesystem::path& userData, const std::filesystem::path& dwx);
  // An install that failed before it started (no dwx, no user data folder).
  static DiscInstall failed(InstallProblem problem, std::string detail);

  DiscInstall(DiscInstall&&) noexcept = default;
  DiscInstall& operator=(DiscInstall&&) noexcept = default;
  DiscInstall(const DiscInstall&) = delete;
  DiscInstall& operator=(const DiscInstall&) = delete;
  ~DiscInstall();

  // Reads what dwx said and starts the next step when one ends.
  void update();

  // Stops it and removes what it wrote.
  void cancel();

  [[nodiscard]] Stage stage() const { return stage_; }
  [[nodiscard]] InstallProblem problem() const { return problem_; }
  // dwx's own words for a failure, or the missing file's name; empty when there is nothing to add.
  [[nodiscard]] const std::string& detail() const { return detail_; }
  // The release's version that dwx identify gave ("us", "eu"...), once known.
  [[nodiscard]] const std::string& version() const { return version_; }
  // Of the whole install: the extraction, then the cook into base.pak.
  [[nodiscard]] int percent() const { return percent_; }
  // The step of dwx extract --progress (read, extract, write, check, upscale), then of dwx cook-pak
  // --progress (cook, pack, check), then done.
  [[nodiscard]] const std::string& step() const { return step_; }
  // The content folder the packs went to, once finished.
  [[nodiscard]] const std::filesystem::path& contentFolder() const { return content_; }

private:
  DiscInstall() = default;

  void fail(InstallProblem problem, std::string detail);
  void startExtraction();
  void finishIdentify(int exitCode);
  void finishExtraction(int exitCode);
  void startCooking();
  void finishCooking(int exitCode);
  void startDwx(std::span<const std::string> arguments);
  void removePartial();

  std::filesystem::path image_;
  std::filesystem::path dwx_;
  std::filesystem::path content_;
  std::filesystem::path partial_;
  std::optional<platform::ChildProcess> process_;
  std::vector<std::string> output_;
  Stage stage_ = Stage::Failed;
  // Within Extracting: dwx cook-pak runs, after dwx extract.
  bool cooking_ = false;
  InstallProblem problem_ = InstallProblem::None;
  std::string detail_;
  std::string version_;
  int percent_ = 0;
  std::string step_;
};

// What dwx said last about a failure: its last line that starts with "dwx: ", without that, or
// nothing.
[[nodiscard]] std::string dwxError(std::span<const std::string> lines);

} // namespace dwe::content
