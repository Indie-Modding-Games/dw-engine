#include <LoadReport.hpp>
#include <dwe/core/log.hpp>
#include <dwe/core/yaml.hpp>

#include <algorithm>
#include <format>
#include <fstream>
#include <utility>

namespace dwe::modules {
namespace {

using core::YamlNode;

YamlNode quotedText(std::string_view text) {
  return YamlNode::scalar(std::string{text}, YamlNode::ScalarStyle::Quoted);
}

YamlNode noteNode(const LoadNote& note) {
  const ReferenceFallback& fallback = fallbackOf(note.reference);
  YamlNode item = YamlNode::mapping();
  item.set("reference", YamlNode::scalar(std::string{fallback.name}));
  item.set("kind", YamlNode::scalar(std::string{outcomeName(note.outcome)}));
  item.set("what", quotedText(note.what));
  item.set("why", quotedText(note.why));
  item.set("fallback", quotedText(fallback.fallback));
  return item;
}

YamlNode reportNode(const LoadReport& report) {
  YamlNode notes = YamlNode::sequence();
  for (const LoadNote& note : report.notes()) {
    notes.append(noteNode(note));
  }
  YamlNode essentials = YamlNode::sequence();
  for (const Essential& essential : report.essentials()) {
    YamlNode item = YamlNode::mapping();
    item.set("what", quotedText(essential.what));
    item.set("why", quotedText(essential.why));
    essentials.append(std::move(item));
  }
  YamlNode root = YamlNode::mapping();
  root.set("format", YamlNode::scalar("2"));
  root.set("notes", std::move(notes));
  root.set("essentials", std::move(essentials));
  return root;
}

} // namespace

void LoadReport::add(Reference reference, std::string_view what, std::string_view why) {
  note(reference, fallbackOf(reference).outcome, what, why);
}

void LoadReport::conflict(Reference reference, std::string_view what, std::string_view why) {
  note(reference, LoadOutcome::Conflict, what, why);
}

void LoadReport::essential(std::string_view what, std::string_view why) {
  if (std::ranges::any_of(essentials_, [what](const Essential& e) { return e.what == what; })) {
    return;
  }
  essentials_.push_back({.what = std::string{what}, .why = std::string{why}});
  rewrite();
}

core::Result<void> LoadReport::keepWritten(std::filesystem::path file) {
  file_ = std::move(file);
  return file_.empty() ? core::Result<void>{} : writeLoadReport(*this, file_);
}

bool LoadReport::disabled(std::string_view what) const {
  return std::ranges::any_of(notes_, [what](const LoadNote& note) {
    return note.outcome == LoadOutcome::Disabled && note.what == what;
  });
}

bool LoadReport::noted(Reference reference, std::string_view what) const {
  return std::ranges::any_of(notes_, [&](const LoadNote& note) {
    return note.reference == reference && note.what == what;
  });
}

void LoadReport::note(Reference reference, LoadOutcome outcome, std::string_view what,
                      std::string_view why) {
  if (noted(reference, what)) {
    return;
  }
  core::logInfo("load: {} {} {}: {} ({})", outcomeName(outcome), fallbackOf(reference).name, what,
                why, fallbackOf(reference).fallback);
  notes_.push_back({.reference = reference,
                    .outcome = outcome,
                    .what = std::string{what},
                    .why = std::string{why}});
  rewrite();
}

void LoadReport::rewrite() const {
  if (file_.empty()) {
    return;
  }
  if (auto written = writeLoadReport(*this, file_); !written) {
    core::logWarning("load: {}", written.error().message);
  }
}

core::Result<void> writeLoadReport(const LoadReport& report, const std::filesystem::path& file) {
  auto text = core::emitYaml(reportNode(report));
  if (!text) {
    return std::unexpected{text.error()};
  }
  std::ofstream stream{file, std::ios::binary | std::ios::trunc};
  stream << *text;
  if (!stream) {
    return core::fail(std::format("{}: could not write the load report", file.string()));
  }
  return {};
}

} // namespace dwe::modules
