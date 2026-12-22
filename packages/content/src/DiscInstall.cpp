#include <AssetsExtractorVersion.hpp>
#include <CoreYaml.hpp>
#include <DiscInstall.hpp>
#include <FileSystem.hpp>
#include <VirtualFileSystem.hpp>

#include <algorithm>
#include <cctype>
#include <charconv>
#include <format>
#include <fstream>
#include <ranges>
#include <span>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "install/InstallPipeline.hpp"
#include "text.hpp"

namespace dwe::content {
namespace {

constexpr std::string_view ProgressPrefix = "progress ";
constexpr std::string_view DwxErrorPrefix = "dwx: ";
// The keys of the install record.
constexpr std::string_view RecordVersionKey = "extractor_version";
constexpr std::string_view RecordImageKey = "disc_image";
constexpr std::string_view RecordComment =
    "# Written by the game when it read the player's disc; another extractor version reads it "
    "again.\n";

} // namespace

bool hasBasePack(const std::filesystem::path& content) {
  std::error_code error;
  return std::filesystem::is_regular_file(content / BasePackArchiveName, error) ||
         std::filesystem::is_regular_file(content / BasePackFolderName / "pack.yaml", error);
}

bool hasDuelPack(const std::filesystem::path& content) {
  std::error_code error;
  return std::filesystem::is_regular_file(content / DuelPackArchiveName, error) ||
         std::filesystem::is_regular_file(content / DuelPackFolderName / "pack.yaml", error);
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

DiscInstall::DiscInstall(std::unique_ptr<InstallPipeline> pipeline)
    : pipeline_{std::move(pipeline)} {}
DiscInstall::DiscInstall(DiscInstall&&) noexcept = default;
DiscInstall& DiscInstall::operator=(DiscInstall&&) noexcept = default;
DiscInstall::~DiscInstall() = default;

DiscInstall DiscInstall::start(const std::filesystem::path& image,
                               const std::filesystem::path& userData,
                               const std::filesystem::path& dwx) {
  auto pipeline = std::make_unique<InstallPipeline>(
      InstallFolders{.image = image,
                     .content = userData / InstalledContentFolderName,
                     .partial = userData / PartialContentFolderName},
      dwx);
  pipeline->identify();
  return DiscInstall{std::move(pipeline)};
}

DiscInstall DiscInstall::failed(InstallProblem problem, std::string detail) {
  auto pipeline = std::make_unique<InstallPipeline>(InstallFolders{}, std::filesystem::path{});
  pipeline->fail(problem, std::move(detail));
  return DiscInstall{std::move(pipeline)};
}

void DiscInstall::update() {
  pipeline_->update();
}
void DiscInstall::cancel() {
  pipeline_->cancel();
}
DiscInstall::Stage DiscInstall::stage() const {
  return pipeline_->status().stage;
}
InstallProblem DiscInstall::problem() const {
  return pipeline_->status().problem;
}
const std::string& DiscInstall::detail() const {
  return pipeline_->status().detail;
}
const std::string& DiscInstall::version() const {
  return pipeline_->status().version;
}
int DiscInstall::percent() const {
  return pipeline_->status().percent;
}
const std::string& DiscInstall::step() const {
  return pipeline_->status().step;
}
const std::filesystem::path& DiscInstall::contentFolder() const {
  return pipeline_->folders().content;
}

} // namespace dwe::content
