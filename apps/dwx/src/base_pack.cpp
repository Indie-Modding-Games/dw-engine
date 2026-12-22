#include "base_pack.hpp"

#include <AssetsContentCheck.hpp>
#include <CoreParallel.hpp>
#include <CoreSha1.hpp>
#include <CoreYaml.hpp>
#include <FileSystem.hpp>
#include <PackManifest.hpp>
#include <VirtualFileSystem.hpp>

#include <algorithm>
#include <array>
#include <format>
#include <fstream>
#include <iterator>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

#include "SpeciesFolders.hpp"
#include "YamlScalars.hpp"
#include "asset_names.hpp"
#include "dwx.hpp"

namespace dwe::dwx {

namespace {

using core::YamlNode;
using yaml::number;
using yaml::quoted;
using yaml::quotedList;

constexpr std::string_view PackVersion = "0.1.0";
constexpr std::string_view BaseManifestFile = "pack.yaml";
// The tool's own files go in its folder of the pack, so their ids cannot clash with an asset's.
constexpr std::string_view ToolFolder = "dwx/";
constexpr std::string_view CoverageFile = "dwx/coverage.yaml";
// Hidden, so the virtual file system does not take it for an asset.
constexpr std::string_view MarkerFile = ".dwx-extract";
constexpr std::string_view MarkerText =
    "Written by dwx extract. The next extraction empties this folder.\n";
// The manifest takes this asset id.
constexpr std::string_view ManifestId = "pack";

bool isExtension(std::string_view extension) {
  return !extension.empty() && std::ranges::all_of(extension, [](char c) {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
  });
}

// Opens a file to write it from its start; a failure says the system's reason.
core::Result<std::ofstream> openToWrite(const std::filesystem::path& file) {
  std::ofstream stream{file, std::ios::binary | std::ios::trunc};
  if (!stream) {
    return core::fail(std::format("cannot write {}: {}", file.string(), assets::lastOpenError()));
  }
  return stream;
}

// Writes an output: its bytes, or what its stream gives, part by part.
core::Result<void> writeOutput(const std::filesystem::path& file, const OutputFile& output) {
  if (!output.stream) {
    return writeFile(file, output.bytes);
  }
  std::error_code error;
  std::filesystem::create_directories(file.parent_path(), error);
  if (error) {
    return core::fail(
        std::format("cannot create {}: {}", file.parent_path().string(), error.message()));
  }
  auto opened = openToWrite(file);
  if (!opened) {
    return std::unexpected{opened.error()};
  }
  std::ofstream& stream = *opened;
  const auto written = output.stream([&](std::span<const std::byte> part) -> core::Result<void> {
    stream.write(reinterpret_cast<const char*>(part.data()),
                 static_cast<std::streamsize>(part.size()));
    if (!stream) {
      return core::fail(std::format("cannot write {}", file.string()));
    }
    return {};
  });
  if (!written) {
    return core::fail(std::format("{}: {}", file.string(), written.error().message));
  }
  stream.close();
  if (!stream) {
    return core::fail(std::format("cannot write {}", file.string()));
  }
  return {};
}

// The id of the pack whose manifest is in folder when it is not pack's, or nothing.
std::string otherPackId(const std::filesystem::path& folder, const PackSpec& pack) {
  std::ifstream file{folder / BaseManifestFile, std::ios::binary};
  if (!file) {
    return {};
  }
  const std::string text{std::istreambuf_iterator<char>{file}, std::istreambuf_iterator<char>{}};
  const auto manifest = assets::parsePackManifest(text);
  if (!manifest || manifest->id == pack.id) {
    return {};
  }
  return manifest->id;
}

core::Result<std::string> manifestYaml(const PackSpec& pack) {
  YamlNode manifest = YamlNode::mapping();
  manifest.set("id", YamlNode::scalar(std::string{pack.id}));
  manifest.set("version", YamlNode::scalar(std::string{PackVersion}));
  manifest.set("layer", YamlNode::scalar("base"));
  manifest.set("name", quoted(std::string{pack.name}));
  manifest.set("description", quoted(std::string{pack.description}));
  YamlNode schemas = YamlNode::mapping();
  for (const auto& rule : *pack.schemas) {
    YamlNode ids = YamlNode::sequence();
    for (const std::string_view id : rule.ids) {
      ids.append(quoted(std::string{id}));
    }
    schemas.set(std::string{rule.schema}, std::move(ids));
  }
  manifest.set("schemas", std::move(schemas));
  return core::emitYaml(manifest);
}

// The most threads an extraction uses. Files are independent, so they are hashed and extracted in
// parallel; the results are put together in path order, so the output does not depend on the number
// of threads.
constexpr unsigned BaseMaxThreads = 16;

// Lets several threads read one sector source: reads take turns, and each thread gets its own copy
// of the user data, valid until that thread's next read.
class SharedSectorSource final : public formats::disc::SectorSource {
public:
  explicit SharedSectorSource(formats::disc::SectorSource& source) : source_(&source) {}

  [[nodiscard]] std::uint32_t sectorCount() const override { return source_->sectorCount(); }

  core::Result<formats::disc::SectorData> readSector(std::uint32_t lba) override {
    const std::scoped_lock lock{mutex_};
    std::vector<std::byte>& copy = copies_[std::this_thread::get_id()];
    auto sector = source_->readSector(lba);
    if (!sector) {
      return sector;
    }
    copy.assign(sector->userData.begin(), sector->userData.end());
    return formats::disc::SectorData{
        .form = sector->form, .userData = copy, .subheader = sector->subheader};
  }

private:
  formats::disc::SectorSource* source_;
  std::mutex mutex_;
  std::map<std::thread::id, std::vector<std::byte>> copies_;
};

// What a worker made of one file.
struct FileWork {
  std::optional<core::Result<core::Sha1Digest>> digest;
  const Extractor* extractor = nullptr;
  std::optional<core::Result<Extraction>> extraction;
  std::vector<core::Sha1Digest> outputDigests; // of each output's bytes, to find duplicates
};

// Hashes a file and runs the extractor that takes it, if one does.
FileWork extractFile(formats::disc::SectorSource& source, const Disc& view,
                     std::span<const Extractor> registry, const formats::disc::IsoFile& file) {
  FileWork item;
  item.digest = formats::disc::hashIsoFile(source, file);
  item.extractor = findExtractor(registry, file.path);
  if (!*item.digest || item.extractor == nullptr) {
    return item;
  }
  item.extraction = item.extractor->extract(view, file);
  if (!*item.extraction) {
    return item;
  }
  for (const auto& output : (*item.extraction)->outputs) {
    item.outputDigests.push_back(core::sha1(output.bytes));
  }
  return item;
}

// Hashes every file and runs the extractor that takes it, on several threads.
std::vector<FileWork> extractFiles(const Disc& disc, std::span<const Extractor> registry,
                                   const FileProgress& onFile) {
  SharedSectorSource shared{disc.source()};
  const Disc view{shared, disc.volume(), disc.info(), disc.tables()};
  const auto& files = disc.volume().files;
  std::vector<FileWork> work(files.size());
  std::mutex progressMutex;
  std::size_t done = 0;
  core::runInParallel(files.size(), BaseMaxThreads, [&](std::size_t i) {
    work[i] = extractFile(shared, view, registry, files[i]);
    if (onFile) {
      const std::scoped_lock lock{progressMutex};
      onFile(++done, files.size());
    }
  });
  return work;
}

// Groups the outputs with the same extension and bytes, in the order of their first output;
// streamed outputs are left out.
std::vector<std::vector<std::string>> findDuplicates(const std::vector<OutputFile>& outputs,
                                                     const std::vector<core::Sha1Digest>& digests) {
  std::map<std::string, std::vector<std::string>> byContent;
  std::vector<std::string> order;
  for (std::size_t i = 0; i < outputs.size(); ++i) {
    const OutputFile& output = outputs[i];
    if (output.stream) {
      continue;
    }
    const std::string key = std::format("{}:{}", output.extension, core::toHex(digests[i]));
    auto& paths = byContent[key];
    if (paths.empty()) {
      order.push_back(key);
    }
    paths.push_back(outputPath(output));
  }
  std::vector<std::vector<std::string>> groups;
  for (const auto& key : order) {
    if (auto& paths = byContent[key]; paths.size() > 1) {
      groups.push_back(std::move(paths));
    }
  }
  return groups;
}

} // namespace

core::Result<void> writeFile(const std::filesystem::path& file, std::span<const std::byte> bytes) {
  std::error_code error;
  std::filesystem::create_directories(file.parent_path(), error);
  if (error) {
    return core::fail(
        std::format("cannot create {}: {}", file.parent_path().string(), error.message()));
  }
  auto stream = openToWrite(file);
  if (!stream) {
    return std::unexpected{stream.error()};
  }
  stream->write(reinterpret_cast<const char*>(bytes.data()),
                static_cast<std::streamsize>(bytes.size()));
  stream->close();
  if (!*stream) {
    return core::fail(std::format("cannot write {}", file.string()));
  }
  return {};
}

namespace {

// What the run has collected so far: its outputs, the asset ids taken and the outputs' digests.
struct Collected {
  ExtractionRun& run;
  std::set<std::string, std::less<>>& ids;
  std::vector<core::Sha1Digest>& outputDigests;
};

// Checks an extraction's outputs and moves them into the run, their paths into the report.
core::Result<void> addOutputs(const formats::disc::IsoFile& file, const Extractor& extractor,
                              Extraction& extraction, FileReport& report, Collected& collected) {
  for (auto& output : extraction.outputs) {
    if (!isExtension(output.extension)) {
      return core::fail(std::format("{}: extractor {} gave '{}' the extension '{}'", file.path,
                                    extractor.name, output.id.str(), output.extension));
    }
    if (output.id.str().starts_with(ToolFolder) || !collected.ids.insert(output.id.str()).second) {
      return core::fail(std::format("{}: extractor {} gave the asset id '{}' twice or a reserved "
                                    "one",
                                    file.path, extractor.name, output.id.str()));
    }
    report.outputs.push_back(outputPath(output));
    collected.run.outputs.push_back(std::move(output));
  }
  return {};
}

// Puts what the file's extractor made into its report and the run.
core::Result<void> addExtraction(const formats::disc::IsoFile& file, FileWork& item,
                                 FileReport& report, Collected& collected) {
  const Extractor& extractor = *item.extractor;
  report.extractor = extractor.name;
  if (!item.extraction) {
    return core::fail(std::format("{}: extractor {} did not run", file.path, extractor.name));
  }
  auto& extraction = *item.extraction;
  if (!extraction) {
    report.unknowns.push_back(std::format("not extracted: {}", extraction.error().message));
  } else {
    if (auto added = addOutputs(file, extractor, *extraction, report, collected); !added) {
      return added;
    }
    collected.outputDigests.insert(collected.outputDigests.end(), item.outputDigests.begin(),
                                   item.outputDigests.end());
    report.unknowns = std::move(extraction->unknowns);
    report.notes = std::move(extraction->notes);
  }
  report.status = report.unknowns.empty() ? FileStatus::Extracted : FileStatus::Partial;
  return {};
}

} // namespace

core::Result<ExtractionRun> runExtractors(const Disc& disc, std::span<const Extractor> registry,
                                          const FileProgress& onFile) {
  ExtractionRun run;
  std::set<std::string, std::less<>> ids{std::string{ManifestId}};
  auto work = extractFiles(disc, registry, onFile);
  std::vector<core::Sha1Digest> outputDigests;
  Collected collected{.run = run, .ids = ids, .outputDigests = outputDigests};
  for (std::size_t i = 0; i < work.size(); ++i) {
    const auto& file = disc.volume().files[i];
    FileWork& item = work[i];
    if (!item.digest) {
      return core::fail(std::format("{}: the file was not read", file.path));
    }
    const auto& digest = *item.digest;
    if (!digest) {
      return core::fail(std::format("{}: {}", file.path, digest.error().message));
    }
    FileReport report{.file = file,
                      .sha1 = core::toHex(*digest),
                      .extractor = {},
                      .status = FileStatus::Pending,
                      .outputs = {},
                      .unknowns = {},
                      .notes = {}};
    if (item.extractor != nullptr) {
      if (auto added = addExtraction(file, item, report, collected); !added) {
        return std::unexpected{added.error()};
      }
    }
    run.files.push_back(std::move(report));
  }
  run.duplicates = findDuplicates(run.outputs, outputDigests);
  if (auto split = splitSpeciesTables(run); !split) {
    return std::unexpected{split.error()};
  }
  return run;
}

const PackSpec& basePackSpec() {
  static const PackSpec spec{.id = "base",
                             .name = "Base",
                             .description = "Extracted from the user's disc by dwx extract",
                             .schemas = &names::documentSchemas()};
  return spec;
}

const PackSpec& duelPackSpec() {
  static const PackSpec spec{.id = "duel_base",
                             .name = "Card duel",
                             .description =
                                 "Extracted from the user's card game disc by dwx extract",
                             .schemas = &names::duelDocumentSchemas()};
  return spec;
}

bool writtenByExtract(const std::filesystem::path& folder) {
  std::error_code error;
  return std::filesystem::is_regular_file(folder / MarkerFile, error);
}

core::Result<void> prepareOutputFolder(const std::filesystem::path& folder, bool force,
                                       const PackSpec& pack) {
  std::error_code error;
  if (!std::filesystem::exists(folder, error)) {
    std::filesystem::create_directories(folder, error);
    if (error) {
      return core::fail(std::format("cannot create {}: {}", folder.string(), error.message()));
    }
    return {};
  }
  if (!std::filesystem::is_directory(folder, error)) {
    return core::fail(std::format("{} is not a folder", folder.string()));
  }
  if (std::filesystem::is_empty(folder, error)) {
    return {};
  }
  if (auto other = otherPackId(folder, pack); !other.empty()) {
    return core::fail(std::format("{} holds the pack '{}', not '{}'; choose another folder",
                                  folder.string(), other, pack.id));
  }
  if (!writtenByExtract(folder)) {
    if (force) {
      return {};
    }
    return core::fail(
        std::format("{} is not empty and dwx extract did not write it; choose another folder or "
                    "pass --force to write into it without deleting anything",
                    folder.string()));
  }
  // A previous extraction wrote it: empty it, so files of an older id scheme do not linger.
  // remove_all deletes symbolic links, never what they point to.
  std::vector<std::filesystem::path> entries;
  for (std::filesystem::directory_iterator entry{folder, error};
       !error && entry != std::filesystem::end(entry); entry.increment(error)) {
    entries.push_back(entry->path());
  }
  if (error) {
    return core::fail(std::format("cannot list {}: {}", folder.string(), error.message()));
  }
  for (const auto& entry : entries) {
    std::filesystem::remove_all(entry, error);
    if (error) {
      return core::fail(std::format("cannot remove {}: {}", entry.string(), error.message()));
    }
  }
  return {};
}

core::Result<void> writeBasePack(const std::filesystem::path& folder, const ExtractionRun& run,
                                 const DiscInfo& info, const PackSpec& pack) {
  const auto manifest = manifestYaml(pack);
  if (!manifest) {
    return std::unexpected{manifest.error()};
  }
  const auto coverage = coverageYaml(run, info);
  if (!coverage) {
    return std::unexpected{coverage.error()};
  }
  for (const auto& output : run.outputs) {
    if (auto written = writeOutput(folder / outputPath(output), output); !written) {
      return written;
    }
  }
  for (const auto& [name, text] :
       {std::pair{BaseManifestFile, std::string_view{*manifest}},
        std::pair{CoverageFile, std::string_view{*coverage}}, std::pair{MarkerFile, MarkerText}}) {
    if (auto written = writeText(folder / name, text); !written) {
      return written;
    }
  }
  return {};
}

core::Result<std::size_t> checkBasePack(const std::filesystem::path& folder,
                                        const ExtractionRun& run,
                                        std::vector<std::string>* warnings, const PackSpec& pack) {
  const assets::DiskFileSystem disk;
  const std::array roots = {folder};
  auto vfs = assets::VirtualFileSystem::mount(disk, roots, assets::PackOrigin::Engine);
  if (!vfs) {
    return core::fail(std::format("the base pack does not mount: {}", vfs.error().message));
  }
  for (const auto& output : run.outputs) {
    const assets::AssetSource* source = vfs->resolve(output.id);
    if (source == nullptr) {
      return core::fail(std::format("the asset '{}' does not resolve", output.id.str()));
    }
    if (source->packId != pack.id || source->file != folder / outputPath(output)) {
      return core::fail(
          std::format("the asset '{}' resolves to {}", output.id.str(), source->file.string()));
    }
  }
  std::vector<assets::ContentProblem> passedAlone;
  const std::vector<assets::ContentProblem> problems = assets::checkContent(*vfs, &passedAlone);
  if (warnings != nullptr) {
    for (const assets::ContentProblem& problem : passedAlone) {
      warnings->push_back(
          std::format("{} opened only when read again alone: {}", problem.file, problem.message));
    }
  }
  if (!problems.empty()) {
    std::string list;
    for (const assets::ContentProblem& problem : problems) {
      list += std::format("\n  {}: {}", problem.file, problem.message);
    }
    return core::fail(
        std::format("the engine cannot open {} of its assets:{}", problems.size(), list));
  }
  return vfs->ids().size();
}

} // namespace dwe::dwx
