#include <CoreYaml.hpp>

#include <cstddef>
#include <cstdint>
#include <format>
#include <string>
#include <string_view>

#include "YamlScalars.hpp"
#include "base_pack.hpp"
#include "dwx.hpp"

namespace dwe::dwx {

namespace {

using core::YamlNode;
using yaml::number;
using yaml::quoted;
using yaml::quotedList;

} // namespace

std::string_view fileStatusName(FileStatus status) {
  switch (status) {
  case FileStatus::Extracted:
    return "extracted";
  case FileStatus::Partial:
    return "partial";
  case FileStatus::Pending:
    return "pending";
  }
  return "unknown";
}

CoverageSummary summarize(const ExtractionRun& run) {
  CoverageSummary summary;
  summary.files = run.files.size();
  summary.outputs = run.outputs.size();
  for (const auto& group : run.duplicates) {
    summary.duplicates += group.size() - 1;
  }
  for (const auto& report : run.files) {
    summary.bytes += report.file.size;
    switch (report.status) {
    case FileStatus::Extracted:
      ++summary.extracted;
      summary.bytesCovered += report.file.size;
      break;
    case FileStatus::Partial:
      ++summary.partial;
      summary.bytesCovered += report.file.size;
      break;
    case FileStatus::Pending:
      ++summary.pending;
      break;
    }
  }
  return summary;
}

core::Result<std::string> coverageYaml(const ExtractionRun& run, const DiscInfo& info) {
  YamlNode disc = YamlNode::mapping();
  disc.set("volume", quoted(info.volumeId));
  disc.set("executable", quoted(info.executablePath));
  disc.set("executable_sha1", quoted(info.executableSha1));
  disc.set("version", quoted(info.version));

  const CoverageSummary summary = summarize(run);
  YamlNode totals = YamlNode::mapping();
  totals.set("files", number(summary.files));
  totals.set("extracted", number(summary.extracted));
  totals.set("partial", number(summary.partial));
  totals.set("pending", number(summary.pending));
  totals.set("bytes", number(summary.bytes));
  totals.set("bytes_covered", number(summary.bytesCovered));
  totals.set("outputs", number(summary.outputs));
  totals.set("duplicate_outputs", number(summary.duplicates));

  YamlNode files = YamlNode::sequence();
  for (const auto& report : run.files) {
    YamlNode entry = YamlNode::mapping();
    entry.set("path", quoted(report.file.path));
    entry.set("size", number(report.file.size));
    entry.set("sha1", quoted(report.sha1));
    entry.set("status", YamlNode::scalar(std::string{fileStatusName(report.status)}));
    if (!report.extractor.empty()) {
      entry.set("extractor", quoted(std::string{report.extractor}));
    }
    if (!report.outputs.empty()) {
      entry.set("outputs", quotedList(report.outputs));
    }
    if (!report.unknowns.empty()) {
      entry.set("unknowns", quotedList(report.unknowns));
    }
    if (!report.notes.empty()) {
      entry.set("notes", quotedList(report.notes));
    }
    files.append(std::move(entry));
  }

  YamlNode root = YamlNode::mapping();
  root.set("disc", std::move(disc));
  root.set("summary", std::move(totals));
  root.set("files", std::move(files));
  YamlNode duplicates = YamlNode::sequence();
  for (const auto& group : run.duplicates) {
    duplicates.append(quotedList(group));
  }
  root.set("duplicates", std::move(duplicates));
  return core::emitYaml(root);
}

} // namespace dwe::dwx
