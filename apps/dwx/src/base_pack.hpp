#pragma once

#include <CoreError.hpp>
#include <DiscIso9660.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "asset_names.hpp"
#include "extractor.hpp"

namespace dwe::dwx {

// How much of a disc file the extraction covers.
enum class FileStatus : std::uint8_t {
  Extracted, // an extractor took it and understood all of it
  Partial,   // an extractor took it but reported unknowns
  Pending,   // no extractor takes it yet
};

// Returns the name of a status, as the coverage report writes it.
std::string_view fileStatusName(FileStatus status);

// The coverage of one disc file.
struct FileReport {
  formats::disc::IsoFile file;
  std::string sha1;
  std::string_view extractor; // empty when pending
  FileStatus status = FileStatus::Pending;
  std::vector<std::string> outputs; // paths inside the pack
  std::vector<std::string> unknowns;
  std::vector<std::string> notes;
};

// Everything one extraction made, in the volume's path order.
struct ExtractionRun {
  std::vector<FileReport> files;
  std::vector<OutputFile> outputs;
  // Outputs with the same extension and bytes, as groups of paths in output order; the same image
  // stored in several disc files gives one group.
  std::vector<std::vector<std::string>> duplicates;
};

// The totals of an extraction.
struct CoverageSummary {
  std::size_t files = 0;
  std::size_t extracted = 0;
  std::size_t partial = 0;
  std::size_t pending = 0;
  std::uint64_t bytes = 0;
  std::uint64_t bytesCovered = 0; // in files that are extracted or partial
  std::size_t outputs = 0;
  std::size_t duplicates = 0; // outputs that repeat an earlier one
};

// Hashes every file of the volume and runs the extractor that takes it, on several threads; the run
// is the same whatever the number of threads. An extractor that fails leaves its file partial, with
// the error as an unknown; two outputs with the same asset id, or one in the tool's own folder
// (dwx/), are an error of the tool. onFile, when given, is told after each file how many of them
// are done, from one thread at a time.
using FileProgress = std::function<void(std::size_t done, std::size_t total)>;
core::Result<ExtractionRun> runExtractors(const Disc& disc, std::span<const Extractor> registry,
                                          const FileProgress& onFile = {});

// Counts the files of each status and the bytes covered.
CoverageSummary summarize(const ExtractionRun& run);

// Writes the coverage report: the disc, the totals, per file its path, size, SHA-1, extractor,
// status, outputs, unknowns and notes, and the groups of duplicate outputs. The same run gives the
// same text.
core::Result<std::string> coverageYaml(const ExtractionRun& run, const DiscInfo& info);

// A pack dwx extract writes: the first game's base pack or the card game's.
struct PackSpec {
  std::string_view id;
  std::string_view name;
  std::string_view description;
  // The schema of every YAML document it writes, in the order its manifest lists them.
  const std::vector<names::DocumentSchema>* schemas = nullptr;
};

// The pack of the first game's disc: base.
const PackSpec& basePackSpec();

// The pack of the card game's disc: duel_base (packages/content/src/DiscInstall.hpp).
const PackSpec& duelPackSpec();

// Whether dwx extract wrote the base pack in folder: it leaves a marker there.
[[nodiscard]] bool writtenByExtract(const std::filesystem::path& folder);

// Makes the output folder ready: creates it, or empties it if a previous extraction wrote it. A
// folder with other files is refused unless force is set, and then nothing in it is deleted. A
// folder whose pack.yaml names another pack is refused even with force, so one disc never
// overwrites the other's pack.
core::Result<void> prepareOutputFolder(const std::filesystem::path& folder, bool force,
                                       const PackSpec& pack = basePackSpec());

// Writes the base pack into a prepared folder: its manifest, every output, the coverage report and
// the marker that lets the next extraction replace it.
core::Result<void> writeBasePack(const std::filesystem::path& folder, const ExtractionRun& run,
                                 const DiscInfo& info, const PackSpec& pack = basePackSpec());

// Mounts the written pack with the engine's virtual file system, checks that every output resolves
// to its file and opens every asset with the engine's readers (assets::checkContent). Returns how
// many assets the pack has; warnings, when given, gets one line per asset that failed beside the
// others but opened when read again alone.
core::Result<std::size_t> checkBasePack(const std::filesystem::path& folder,
                                        const ExtractionRun& run,
                                        std::vector<std::string>* warnings = nullptr,
                                        const PackSpec& pack = basePackSpec());

} // namespace dwe::dwx
