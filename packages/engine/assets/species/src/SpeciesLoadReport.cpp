#include <SpeciesCatalog.hpp>
#include <SpeciesLoadReport.hpp>
#include <dwe/assets/digimon_table.hpp>
#include <dwe/core/yaml.hpp>

#include <format>
#include <fstream>
#include <iterator>
#include <string>

namespace dwe::species {

namespace {

using core::YamlNode;

std::string_view kindName(CatalogNoteKind kind) {
  switch (kind) {
  case CatalogNoteKind::Pruned:
    return "pruned";
  case CatalogNoteKind::Disabled:
    return "disabled";
  case CatalogNoteKind::Conflict:
    return "conflict";
  case CatalogNoteKind::Fallback:
    return "fallback";
  }
  return "pruned";
}

YamlNode quotedScalar(std::string_view text) {
  return YamlNode::scalar(std::string{text}, YamlNode::ScalarStyle::Quoted);
}

YamlNode noteNode(const CatalogNote& note) {
  YamlNode item = YamlNode::mapping();
  item.set("kind", YamlNode::scalar(std::string{kindName(note.kind)}));
  item.set("what", quotedScalar(note.what));
  item.set("why", quotedScalar(note.why));
  return item;
}

core::Result<void> writeReport(const std::filesystem::path& folder, YamlNode notes) {
  YamlNode root = YamlNode::mapping();
  root.set("format", YamlNode::scalar("1"));
  root.set("notes", std::move(notes));
  auto text = core::emitYaml(root);
  if (!text) {
    return std::unexpected{text.error()};
  }
  const std::filesystem::path file = folder / SpeciesLoadReportFile;
  std::ofstream stream{file, std::ios::binary | std::ios::trunc};
  stream << *text;
  if (!stream) {
    return core::fail(std::format("{}: could not write the load report", file.string()));
  }
  return {};
}

YamlNode writtenNotes(const std::filesystem::path& file) {
  YamlNode notes = YamlNode::sequence();
  std::ifstream stream{file, std::ios::binary};
  const std::string text{std::istreambuf_iterator<char>{stream}, {}};
  auto root = core::parseYaml(text);
  const YamlNode* written = root && root->isMapping() ? root->find("notes") : nullptr;
  if (written != nullptr && written->isSequence()) {
    for (const YamlNode& item : written->items()) {
      notes.append(item);
    }
  }
  return notes;
}

} // namespace

std::vector<CatalogNote> speciesLoadNotes(const SpeciesPacks& packs,
                                          const assets::VirtualFileSystem& files) {
  std::vector<CatalogNote> notes;
  for (const SpeciesLeftOut& left : packs.leftOut()) {
    notes.push_back({.kind = CatalogNoteKind::Disabled, .what = left.folder, .why = left.reason});
  }
  auto catalog = SpeciesCatalog::read(files);
  if (!catalog) {
    notes.push_back(
        {.kind = CatalogNoteKind::Disabled, .what = "species", .why = catalog.error().message});
    return notes;
  }
  notes.insert(notes.end(), catalog->notes().begin(), catalog->notes().end());
  const auto table = assets::loadDigimonTable(files, *assets::AssetId::parse("data/digimon"));
  if (!table) {
    notes.push_back(
        {.kind = CatalogNoteKind::Disabled, .what = "species", .why = table.error().message});
    return notes;
  }
  const EdgeSelection selection =
      catalog->activeEdges([&](std::string_view id) { return table->find(id) != nullptr; });
  notes.insert(notes.end(), selection.pruned.begin(), selection.pruned.end());
  return notes;
}

core::Result<void> writeSpeciesLoadReport(const std::filesystem::path& folder,
                                          std::span<const CatalogNote> notes) {
  YamlNode list = YamlNode::sequence();
  for (const CatalogNote& note : notes) {
    list.append(noteNode(note));
  }
  return writeReport(folder, std::move(list));
}

core::Result<void> appendSpeciesLoadReport(const std::filesystem::path& folder,
                                           const CatalogNote& note) {
  YamlNode list = writtenNotes(folder / SpeciesLoadReportFile);
  list.append(noteNode(note));
  return writeReport(folder, std::move(list));
}

} // namespace dwe::species
