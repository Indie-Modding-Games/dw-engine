#include "SpeciesFolders.hpp"

#include <AssetsOriginalSpeciesTables.hpp>
#include <CoreYaml.hpp>

#include <algorithm>
#include <charconv>
#include <format>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::dwx {
namespace {

using core::YamlNode;

constexpr std::string_view DigimonTable = "data/digimon";
constexpr std::string_view RaiseTable = "data/raise";
constexpr std::string_view EvolutionTable = "data/evolution";
constexpr std::string_view ChartTable = "data/evolution_chart";
constexpr std::string_view SkeletonTable = "data/skeletons";
constexpr std::string_view SpeciesMainText = "text/en/main";
constexpr std::string_view NamePrefix = "digimon_names.";
constexpr std::string_view SkeletonSection = "skeletons";
constexpr std::string_view SkeletonSpecies = "digimon";
constexpr std::string_view BonesKey = "bones";
constexpr std::string_view SpeciesYamlExtension = "yaml";

OutputFile* findOutput(ExtractionRun& run, std::string_view id) {
  const auto found = std::ranges::find_if(
      run.outputs, [id](const OutputFile& output) { return output.id.str() == id; });
  return found == run.outputs.end() ? nullptr : &*found;
}

std::string_view outputTextOf(const OutputFile& output) {
  return {reinterpret_cast<const char*>(output.bytes.data()), output.bytes.size()};
}

core::Result<std::optional<YamlNode>> parsed(ExtractionRun& run, std::string_view id) {
  const OutputFile* output = findOutput(run, id);
  if (output == nullptr) {
    return std::optional<YamlNode>{};
  }
  auto document = core::parseYaml(outputTextOf(*output));
  if (!document) {
    return core::fail(std::format("{}: {}", id, document.error().message));
  }
  return std::optional<YamlNode>{std::move(*document)};
}

std::optional<std::size_t> nameSlot(std::string_view key) {
  if (!key.starts_with(NamePrefix)) {
    return std::nullopt;
  }
  const std::string_view digits = key.substr(NamePrefix.size());
  std::size_t slot = 0;
  const auto [end, error] = std::from_chars(digits.data(), digits.data() + digits.size(), slot);
  if (error != std::errc{} || end != digits.data() + digits.size()) {
    return std::nullopt;
  }
  return slot;
}

std::vector<std::string> englishNames(const YamlNode& text) {
  std::vector<std::string> names;
  for (const core::YamlEntry& entry : text.entries()) {
    if (const auto slot = nameSlot(entry.key); slot && entry.value.isScalar()) {
      names.resize(std::max(names.size(), *slot + 1));
      names[*slot] = entry.value.text();
    }
  }
  return names;
}

// The main text without its lines of species' names: dwx writes it one `key: value` line each.
std::vector<std::byte> withoutNames(std::string_view text) {
  std::string kept;
  kept.reserve(text.size());
  while (!text.empty()) {
    const std::size_t end = text.find('\n');
    const std::string_view line =
        text.substr(0, end == std::string_view::npos ? text.size() : end + 1);
    if (!line.starts_with(NamePrefix)) {
      kept += line;
    }
    text.remove_prefix(line.size());
  }
  const auto bytes = std::as_bytes(std::span{kept});
  return {bytes.begin(), bytes.end()};
}

void addSkeletons(const YamlNode& skeletons, assets::FolderDocuments& folders) {
  const YamlNode* rows = skeletons.find(SkeletonSection);
  if (rows == nullptr || !rows->isSequence()) {
    return;
  }
  for (const YamlNode& row : rows->items()) {
    const YamlNode* species = row.find(SkeletonSpecies);
    const YamlNode* bones = row.find(BonesKey);
    if (species == nullptr || bones == nullptr || !species->isScalar()) {
      continue;
    }
    YamlNode skeleton = YamlNode::mapping();
    skeleton.set(std::string{BonesKey}, *bones);
    folders.insert_or_assign(std::format("digimon/{}/skeleton.yaml", species->text()),
                             std::move(skeleton));
  }
}

core::Result<OutputFile> folderOutput(std::string_view path, const YamlNode& document) {
  const std::string_view id = path.substr(0, path.size() - SpeciesYamlExtension.size() - 1);
  auto assetId = assets::AssetId::parse(id);
  if (!assetId) {
    return core::fail(std::format("{}: {}", path, assetId.error().message));
  }
  auto text = core::emitYaml(document);
  if (!text) {
    return core::fail(std::format("{}: {}", path, text.error().message));
  }
  const auto bytes = std::as_bytes(std::span{*text});
  return OutputFile{.id = std::move(*assetId),
                    .extension = std::string{SpeciesYamlExtension},
                    .bytes = {bytes.begin(), bytes.end()}};
}

core::Result<assets::FolderDocuments> speciesFolders(ExtractionRun& run, YamlNode digimon) {
  assets::OriginalTableDocuments tables{.digimon = std::move(digimon)};
  for (auto [id, slot] : {std::pair{RaiseTable, &tables.raise},
                          {EvolutionTable, &tables.evolution},
                          {ChartTable, &tables.chart}}) {
    auto document = parsed(run, id);
    if (!document) {
      return std::unexpected{document.error()};
    }
    *slot = std::move(*document);
  }
  auto text = parsed(run, SpeciesMainText);
  if (!text) {
    return std::unexpected{text.error()};
  }
  if (*text) {
    tables.englishNames = englishNames(**text);
  }
  auto folders = assets::splitOriginalTables(tables);
  if (!folders) {
    return folders;
  }
  auto skeletons = parsed(run, SkeletonTable);
  if (!skeletons) {
    return std::unexpected{skeletons.error()};
  }
  if (*skeletons) {
    addSkeletons(**skeletons, *folders);
  }
  return folders;
}

void replaceInReports(ExtractionRun& run, const std::set<std::string, std::less<>>& removed,
                      std::vector<std::string> added) {
  const std::string anchor = std::format("{}.{}", DigimonTable, SpeciesYamlExtension);
  for (FileReport& report : run.files) {
    const bool owner = std::ranges::contains(report.outputs, anchor);
    std::erase_if(report.outputs,
                  [&removed](const std::string& path) { return removed.contains(path); });
    if (owner) {
      report.outputs.insert(report.outputs.end(), added.begin(), added.end());
    }
  }
  for (auto& group : run.duplicates) {
    std::erase_if(group, [&removed](const std::string& path) { return removed.contains(path); });
  }
  std::erase_if(run.duplicates, [](const auto& group) { return group.size() < 2; });
}

} // namespace

core::Result<void> splitSpeciesTables(ExtractionRun& run) {
  auto digimon = parsed(run, DigimonTable);
  if (!digimon) {
    return std::unexpected{digimon.error()};
  }
  if (!*digimon) {
    return {};
  }
  auto folders = speciesFolders(run, std::move(**digimon));
  if (!folders) {
    return std::unexpected{folders.error()};
  }
  if (OutputFile* text = findOutput(run, SpeciesMainText); text != nullptr) {
    text->bytes = withoutNames(outputTextOf(*text));
  }
  std::set<std::string, std::less<>> removed;
  for (const std::string_view id :
       {DigimonTable, RaiseTable, EvolutionTable, ChartTable, SkeletonTable}) {
    removed.insert(std::format("{}.{}", id, SpeciesYamlExtension));
  }
  std::erase_if(run.outputs, [&removed](const OutputFile& output) {
    return removed.contains(outputPath(output));
  });
  std::vector<std::string> added;
  for (const auto& [path, document] : *folders) {
    auto output = folderOutput(path, document);
    if (!output) {
      return std::unexpected{output.error()};
    }
    if (findOutput(run, output->id.str()) != nullptr) {
      return core::fail(std::format("{}: the species folder repeats an asset id", path));
    }
    added.push_back(path);
    run.outputs.push_back(std::move(*output));
  }
  replaceInReports(run, removed, std::move(added));
  return {};
}

} // namespace dwe::dwx
