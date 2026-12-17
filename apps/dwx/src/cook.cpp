#include "cook.hpp"

#include <CoreSha1.hpp>
#include <CoreYaml.hpp>
#include <FileSystem.hpp>
#include <PackManifest.hpp>
#include <VirtualFileSystem.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdio>
#include <format>
#include <map>
#include <mutex>
#include <optional>
#include <print>
#include <string>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

#include "CookCache.hpp"
#include "GlbCooker.hpp"
#include "audio_cooker.hpp"
#include "dwx.hpp"
#include "texture_cooker.hpp"
#include "video_cooker.hpp"

namespace dwe::dwx {

namespace {

using cooking::Cache;
using cooking::CacheFile;
using cooking::CacheRecord;
using cooking::keptDigest;
using cooking::ManifestName;
using cooking::prepareOutputFolder;
using cooking::removeStaleFiles;
using cooking::textOf;
using cooking::writeCache;
using core::YamlNode;

// The cache key of files copied without a cooker.
constexpr std::string_view CopyKey = "copy";

constexpr std::array CookerRegistry = {
    Cooker{.name = "texture",
           .version = 3,
           .sourceExtension = "png",
           .outputExtension = "ktx2",
           .plan = planTexture,
           .cook = cookTexture},
    Cooker{.name = "glb",
           .version = 1,
           .sourceExtension = "glb",
           .outputExtension = "glb",
           .plan = nullptr,
           .cook = checkGlb},
    Cooker{.name = "audio",
           .version = 1,
           .sourceExtension = "wav",
           .outputExtension = "opus",
           .plan = nullptr,
           .cook = cookAudio},
    Cooker{.name = "video",
           .version = 2,
           .sourceExtension = "y4m",
           .outputExtension = "ivf",
           .plan = nullptr,
           .cook = cookVideo},
};

// The id suffix and type of the YAML file that describes an asset, as dwx extract writes it
// (asset_names: metadataOf).
constexpr std::string_view SidecarSuffix = "_meta";
constexpr std::string_view SidecarExtension = ".yaml";

// The cache key of how an asset is made: copied, or the cooker with the options that change its
// bytes.
std::string cookerKey(const Cooker* cooker, const CookOptions& options) {
  if (cooker == nullptr || options.passThrough) {
    return std::string{CopyKey};
  }
  return std::format("{}/{}{}", cooker->name, cooker->version,
                     options.colorSpace == ColorSpace::Linear ? "/linear" : "");
}

// Reads and parses the sidecar of an asset, if the pack has one.
core::Result<std::optional<YamlNode>>
readSidecar(const assets::FileSystem& fileSystem, const std::filesystem::path& pack,
            const std::map<std::string, std::string, std::less<>>& pathsById,
            const assets::AssetId& id) {
  const auto found = pathsById.find(id.str() + std::string{SidecarSuffix});
  if (found == pathsById.end() || !found->second.ends_with(SidecarExtension)) {
    return std::nullopt;
  }
  const auto bytes = fileSystem.readFile(pack / found->second);
  if (!bytes) {
    return std::unexpected{bytes.error()};
  }
  auto sidecar = core::parseYaml(textOf(*bytes));
  if (!sidecar) {
    return core::fail(
        std::format("{}: {}", (pack / found->second).string(), sidecar.error().message));
  }
  return std::optional{std::move(*sidecar)};
}

// What a cook does with one asset.
enum class Step : std::uint8_t {
  Cook,  // run its cooker
  Copy,  // copy it as is: no cooker takes its type, or its cooker's plan passes it through
  Keep,  // leave what an earlier cook wrote: same source, same cooker, untouched since
  Share, // copy the output of an earlier asset with the same source and cooker
};

// One asset of a cook.
struct Job {
  const assets::PackFile* file = nullptr;
  const Cooker* cooker = nullptr; // null when copied as is
  bool passed = false;            // a cooker takes its type, but its plan passes it through
  CookOptions options;
  std::string outputPath;
  CacheRecord record;
  Step step = Step::Cook;
  std::size_t sharedWith = 0; // the job whose output a shared one copies
  std::uint64_t sourceSize = 0;
  std::uint64_t outputSize = 0;
  core::Result<void> result;
};

// The most threads a cook uses. Assets are independent, so they are hashed and cooked in parallel;
// whatever depends on their order is decided between the parallel steps, so the output does not
// depend on the number of threads.
constexpr unsigned CookMaxThreads = 16;

// Runs task(0) to task(count - 1) on several threads and returns when all are done.
template <typename Task>
void runInParallel(std::size_t count, const Task& task) {
  std::atomic<std::size_t> next{0};
  const auto worker = [&] {
    for (std::size_t index = next++; index < count; index = next++) {
      task(index);
    }
  };
  const unsigned threadCount = std::clamp(std::thread::hardware_concurrency(), 1U, CookMaxThreads);
  std::vector<std::jthread> threads;
  for (unsigned i = 1; i < threadCount; ++i) {
    threads.emplace_back(worker);
  }
  worker();
  // The threads join here, as they go out of scope.
}

// Returns the error of the first job that failed, in path order.
core::Result<void> firstFailure(std::span<const Job> jobs) {
  const auto failed = std::ranges::find_if(jobs, [](const Job& job) { return !job.result; });
  return failed == jobs.end() ? core::Result<void>{} : std::unexpected{failed->result.error()};
}

// Cooks or copies one asset into the output folder and records the digest and size of what it
// wrote.
core::Result<void> produce(Job& job, const std::filesystem::path& pack,
                           const std::filesystem::path& out) {
  const std::filesystem::path sourcePath = pack / job.file->path;
  const auto source = assets::DiskFileSystem{}.readFile(sourcePath);
  if (!source) {
    return std::unexpected{source.error()};
  }
  if (core::toHex(core::sha1(*source)) != job.record.source) {
    return core::fail(std::format("{} changed while cooking", sourcePath.string()));
  }
  const auto bytes = job.cooker == nullptr ? core::Result<std::vector<std::byte>>{*source}
                                           : job.cooker->cook(*source, job.options);
  if (!bytes) {
    return core::fail(std::format("{}: {}", sourcePath.string(), bytes.error().message));
  }
  if (auto saved = writeFile(out / job.outputPath, *bytes); !saved) {
    return saved;
  }
  job.record.sha1 = core::toHex(core::sha1(*bytes));
  job.outputSize = bytes->size();
  return {};
}

// The source pack's files, once its manifest parses.
core::Result<std::vector<assets::PackFile>> listSourceFiles(const assets::DiskFileSystem& disk,
                                                            const std::filesystem::path& pack,
                                                            std::string_view manifest) {
  const auto parsed = assets::parsePackManifest(manifest);
  if (!parsed) {
    return core::fail(
        std::format("{}: {}", (pack / ManifestName).string(), parsed.error().message));
  }
  auto files = assets::listPackFiles(disk, pack);
  if (!files) {
    return core::fail(std::format("pack '{}': {}", parsed->id, files.error().message));
  }
  return files;
}

std::map<std::string, std::string, std::less<>> pathsById(std::span<const assets::PackFile> files) {
  std::map<std::string, std::string, std::less<>> paths;
  for (const assets::PackFile& file : files) {
    paths.emplace(file.id.str(), file.path);
  }
  return paths;
}

// What planning a job reads: the source pack, the cookers and what an earlier cook left.
struct Planning {
  const assets::DiskFileSystem& disk;
  std::span<const Cooker> registry;
  const std::filesystem::path& pack;
  const std::filesystem::path& out;
  const Cache& cache;
  std::map<std::string, std::string, std::less<>> pathsById;
};

// The options the asset's cooker plans from its bytes and sidecar, if it has a planning cooker.
core::Result<void> planOptions(const Planning& planning, Job& job,
                               std::span<const std::byte> source) {
  if (job.cooker == nullptr || job.cooker->plan == nullptr) {
    return {};
  }
  const auto sidecar = readSidecar(planning.disk, planning.pack, planning.pathsById, job.file->id);
  if (!sidecar) {
    return std::unexpected{sidecar.error()};
  }
  auto options = job.cooker->plan(job.file->id, source, *sidecar ? &**sidecar : nullptr);
  if (!options) {
    return core::fail(
        std::format("{}: {}", (planning.pack / job.file->path).string(), options.error().message));
  }
  job.options = *options;
  return {};
}

// Hashes a source, decides how it cooks and checks what an earlier cook left (on a worker thread).
Job planJob(const Planning& planning, const assets::PackFile& file) {
  Job job;
  job.file = &file;
  job.cooker = findCooker(planning.registry, file.path.substr(file.path.rfind('.') + 1));
  const auto source = planning.disk.readFile(planning.pack / file.path);
  if (!source) {
    job.result = std::unexpected{source.error()};
    return job;
  }
  if (auto planned = planOptions(planning, job, *source); !planned) {
    job.result = std::unexpected{planned.error()};
    return job;
  }
  if (job.options.passThrough) {
    job.cooker = nullptr;
    job.passed = true;
  }
  job.outputPath = job.cooker == nullptr
                       ? file.path
                       : std::format("{}.{}", file.id.str(), job.cooker->outputExtension);
  job.sourceSize = source->size();
  job.record = CacheRecord{.source = core::toHex(core::sha1(*source)),
                           .cooker = cookerKey(job.cooker, job.options),
                           .sha1 = {}};
  if (auto kept =
          keptDigest(planning.cache, job.outputPath, job.record, planning.out / job.outputPath)) {
    job.record.sha1 = std::move(*kept);
    job.step = Step::Keep;
  }
  return job;
}

// In path order, so the choice does not depend on the threads: an asset with the same source and
// cooker as an earlier one takes a copy of its output.
void chooseSteps(std::span<Job> jobs) {
  std::map<std::string, std::size_t, std::less<>> firstJobs;
  for (std::size_t index = 0; index < jobs.size(); ++index) {
    Job& job = jobs[index];
    const auto [first, added] =
        firstJobs.try_emplace(std::format("{}:{}", job.record.cooker, job.record.source), index);
    if (job.step == Step::Keep) {
      continue;
    }
    if (added) {
      job.step = job.cooker != nullptr ? Step::Cook : Step::Copy;
    } else {
      job.step = Step::Share;
      job.sharedWith = first->second;
    }
  }
}

bool isProduced(const Job& job) {
  return job.step == Step::Cook || job.step == Step::Copy;
}

// Cooks or copies the jobs that make their own output, on several threads.
core::Result<void> produceAll(std::span<Job> jobs, const std::filesystem::path& pack,
                              const std::filesystem::path& out, const CookProgress& progress) {
  const auto total = static_cast<std::size_t>(std::ranges::count_if(jobs, isProduced));
  std::size_t done = 0;
  std::mutex told;
  runInParallel(jobs.size(), [&](std::size_t index) {
    if (!isProduced(jobs[index])) {
      return;
    }
    jobs[index].result = produce(jobs[index], pack, out);
    if (progress) {
      const std::scoped_lock lock{told};
      progress(++done, total);
    }
  });
  return firstFailure(jobs);
}

CookSummary countSteps(std::span<const Job> jobs) {
  const auto countOf = [&](Step step) {
    return static_cast<std::size_t>(std::ranges::count(jobs, step, &Job::step));
  };
  CookSummary summary;
  summary.assets = jobs.size();
  summary.cooked = countOf(Step::Cook);
  summary.copied = countOf(Step::Copy);
  summary.passed = static_cast<std::size_t>(std::ranges::count_if(
      jobs, [](const Job& job) { return job.step == Step::Copy && job.passed; }));
  summary.copied -= summary.passed;
  summary.kept = countOf(Step::Keep);
  summary.shared = countOf(Step::Share);
  return summary;
}

// Copies the shared outputs, sizes the kept ones and adds up the bytes: the cache of this cook.
core::Result<Cache> finishOutputs(std::span<Job> jobs, const std::filesystem::path& out,
                                  CookSummary& summary) {
  Cache written;
  for (Job& job : jobs) {
    std::error_code error;
    if (job.step == Step::Share) {
      const Job& first = jobs[job.sharedWith];
      std::filesystem::create_directories((out / job.outputPath).parent_path(), error);
      std::filesystem::copy_file(out / first.outputPath, out / job.outputPath,
                                 std::filesystem::copy_options::overwrite_existing, error);
      if (error) {
        return core::fail(
            std::format("cannot write {}: {}", (out / job.outputPath).string(), error.message()));
      }
      job.record.sha1 = first.record.sha1;
      job.outputSize = first.outputSize;
    } else if (job.step == Step::Keep) {
      job.outputSize = std::filesystem::file_size(out / job.outputPath, error);
    }
    summary.sourceBytes += job.sourceSize;
    summary.outputBytes += job.outputSize;
    written.emplace(job.outputPath, job.record);
  }
  return written;
}

// The cooked pack must give the same asset ids as its source.
core::Result<void> checkCookedIds(const assets::DiskFileSystem& disk,
                                  const std::filesystem::path& out,
                                  std::span<const assets::PackFile> files) {
  const auto cooked = assets::listPackFiles(disk, out);
  if (!cooked) {
    return core::fail(std::format("the cooked pack does not list: {}", cooked.error().message));
  }
  if (!std::ranges::equal(*cooked, files, {}, &assets::PackFile::id, &assets::PackFile::id)) {
    return core::fail("the cooked pack does not have the same asset ids as its source");
  }
  return {};
}

} // namespace

void printProgress(int& last, std::size_t done, std::size_t total, std::string_view step) {
  const int percent = total == 0 ? 100 : static_cast<int>((done * 100) / total);
  if (percent != last) {
    last = percent;
    std::println(stderr, "progress {} {}", percent, step);
    std::fflush(stderr);
  }
}

bool isWithin(const std::filesystem::path& path, const std::filesystem::path& folder) {
  const std::filesystem::path relative = path.lexically_relative(folder);
  return !relative.empty() && *relative.begin() != "..";
}

std::span<const Cooker> cookers() {
  return CookerRegistry;
}

const Cooker* findCooker(std::span<const Cooker> registry, std::string_view extension) {
  const auto found = std::ranges::find(registry, extension, &Cooker::sourceExtension);
  return found == registry.end() ? nullptr : &*found;
}

core::Result<CookSummary> cookPack(std::span<const Cooker> registry,
                                   const std::filesystem::path& pack,
                                   const std::filesystem::path& out, const CookProgress& progress) {
  const assets::DiskFileSystem disk;
  const auto manifest = disk.readFile(pack / ManifestName);
  if (!manifest) {
    return std::unexpected{manifest.error()};
  }
  const auto files = listSourceFiles(disk, pack, textOf(*manifest));
  if (!files) {
    return std::unexpected{files.error()};
  }
  const auto cache = prepareOutputFolder(pack, out);
  if (!cache) {
    return std::unexpected{cache.error()};
  }
  const Planning planning{.disk = disk,
                          .registry = registry,
                          .pack = pack,
                          .out = out,
                          .cache = *cache,
                          .pathsById = pathsById(*files)};
  std::vector<Job> jobs(files->size());
  runInParallel(jobs.size(),
                [&](std::size_t index) { jobs[index] = planJob(planning, (*files)[index]); });
  if (auto failed = firstFailure(jobs); !failed) {
    return std::unexpected{failed.error()};
  }
  chooseSteps(jobs);
  if (auto made = produceAll(jobs, pack, out, progress); !made) {
    return std::unexpected{made.error()};
  }
  CookSummary summary = countSteps(jobs);
  const auto written = finishOutputs(jobs, out, summary);
  if (!written) {
    return std::unexpected{written.error()};
  }
  if (auto saved = writeFile(out / ManifestName, *manifest); !saved) {
    return std::unexpected{saved.error()};
  }
  const auto removed = removeStaleFiles(out, *written);
  if (!removed) {
    return std::unexpected{removed.error()};
  }
  summary.removed = *removed;
  if (auto saved = writeCache(out / CacheFile, *written); !saved) {
    return std::unexpected{saved.error()};
  }
  if (auto same = checkCookedIds(disk, out, *files); !same) {
    return std::unexpected{same.error()};
  }
  return summary;
}

int cook(const std::filesystem::path& pack, const std::filesystem::path& out, bool progress) {
  int lastPercent = -1;
  const CookProgress print = [&](std::size_t done, std::size_t total) {
    printProgress(lastPercent, done, total, "cook");
  };
  const auto summary = cookPack(cookers(), pack, out, progress ? print : CookProgress{});
  if (!summary) {
    std::println(stderr, "dwx: {}", summary.error().message);
    return ExitFailed;
  }
  std::println("Cooked pack: {}", out.string());
  std::println(
      "Assets: {} ({} cooked, {} copied, {} passed through as lookup data, {} kept from the last cook, {} "
      "shared with an asset with the same bytes)",
      summary->assets, summary->cooked, summary->copied, summary->passed, summary->kept,
      summary->shared);
  std::println("Bytes: {} of source, {} cooked; {} stale files removed", summary->sourceBytes,
               summary->outputBytes, summary->removed);
  return ExitOk;
}

} // namespace dwe::dwx
