#include <AssetsLuaApi.hpp>
#include <AssetsSpeciesTablesPack.hpp>
#include <ContentId.hpp>
#include <CoreLog.hpp>
#include <CoreYaml.hpp>

#include <format>
#include <vector>

namespace dwe::assets {

namespace {

using core::YamlNode;

constexpr std::string_view BaseVersion = "0.1.0";
constexpr std::string_view NamesBlock = "digimon_names";

YamlNode packQuotedText(std::string_view text) {
  return YamlNode::scalar(std::string{text}, YamlNode::ScalarStyle::Quoted);
}

YamlNode schema(std::string_view path) {
  YamlNode list = YamlNode::sequence();
  list.append(packQuotedText(path));
  return list;
}

YamlNode manifest() {
  YamlNode root = YamlNode::mapping();
  root.set("id", packQuotedText(SpeciesTablesPackId));
  root.set("version", packQuotedText(BaseVersion));
  root.set("layer", packQuotedText("base"));
  root.set("api",
           packQuotedText(std::format("{}.{}", SupportedLuaApi.major, SupportedLuaApi.minor)));
  YamlNode name = YamlNode::mapping();
  name.set("en", packQuotedText("Species of the disc"));
  root.set("name", std::move(name));
  YamlNode base = YamlNode::mapping();
  base.set("id", packQuotedText("base"));
  base.set("min_version", packQuotedText(BaseVersion));
  YamlNode dependencies = YamlNode::sequence();
  dependencies.append(std::move(base));
  root.set("dependencies", std::move(dependencies));
  YamlNode schemas = YamlNode::mapping();
  for (const std::string_view table : {"digimon", "raise", "evolution", "evolution_chart"}) {
    schemas.set(std::string{table}, schema(std::format("data/{}", table)));
  }
  root.set("schemas", std::move(schemas));
  return root;
}

core::Result<void> emitInto(PackFileTexts& files, std::string path, const YamlNode& node) {
  auto text = core::emitYaml(node);
  if (!text) {
    return std::unexpected{text.error()};
  }
  files.insert_or_assign(std::move(path), std::move(*text));
  return {};
}

YamlNode mappingOf(const std::optional<std::string>& text) {
  auto parsed = text ? core::parseYaml(*text) : core::Result<YamlNode>{YamlNode::mapping()};
  return parsed && parsed->isMapping() ? *parsed : YamlNode::mapping();
}

core::Result<std::string> nameOf(const VirtualFileSystem& files, const AssetId& asset) {
  auto bytes = files.read(asset);
  if (!bytes) {
    return std::unexpected{bytes.error()};
  }
  auto text = core::parseYaml({reinterpret_cast<const char*>(bytes->data()), bytes->size()});
  const YamlNode* name = text && text->isMapping() ? text->find("name") : nullptr;
  if (name == nullptr || !name->isScalar() || name->text().empty()) {
    return core::fail(std::format("{}: no name", asset.str()));
  }
  return name->text();
}

core::Result<OriginalSpecies> readOne(const VirtualFileSystem& files, const SpeciesFileSet& set) {
  OriginalSpecies species{.id = set.folder};
  for (const auto& [leaf, into] : {std::pair{"species", &species.species},
                                   {"evolution", &species.evolution},
                                   {"chart", &species.chart}}) {
    auto text = readSpeciesFile(files, set, leaf);
    if (!text) {
      return std::unexpected{text.error()};
    }
    *into = mappingOf(*text);
  }
  const auto index = originalIndexOf(species.species);
  if (!index) {
    return core::fail(std::format("{}: a disc species needs original.index", set.folder));
  }
  species.index = *index;
  for (const auto& [language, asset] : set.texts) {
    auto name = nameOf(files, asset);
    if (!name) {
      core::logWarning("species {}: its {} name is left out: {}", set.folder, language,
                       name.error().message);
      continue;
    }
    species.names.emplace(language, std::move(*name));
  }
  return species;
}

} // namespace

core::Result<std::vector<OriginalSpecies>>
readOriginalSpecies(const VirtualFileSystem& files, std::span<const SpeciesFileSet> folders) {
  std::vector<OriginalSpecies> species;
  for (const SpeciesFileSet& set : folders) {
    if (!set.original) {
      continue;
    }
    auto one = readOne(files, set);
    if (!one) {
      return std::unexpected{one.error()};
    }
    species.push_back(std::move(*one));
  }
  return species;
}

std::string speciesNameKey(std::string_view contentId) {
  if (auto id = ContentId::parse(contentId); id && id->isNamespaced()) {
    return std::format("{}.{}.{}", id->packNamespace(), NamesBlock, id->name());
  }
  return std::format("{}.{}.{}", SpeciesTablesPackId, NamesBlock, contentId);
}

core::Result<PackFileTexts> speciesTablesPackFiles(std::span<const OriginalSpecies> original) {
  PackFileTexts files;
  if (original.empty()) {
    return files;
  }
  auto view = joinOriginalTables(original);
  if (!view) {
    return std::unexpected{view.error()};
  }
  std::vector<std::pair<std::string, const YamlNode*>> documents{
      {"pack.yaml", nullptr},
      {"data/digimon.yaml", &view->digimon},
      {"data/raise.yaml", &view->raise},
      {"data/evolution.yaml", &view->evolution},
      {"data/evolution_chart.yaml", &view->chart}};
  for (const auto& [language, names] : view->names) {
    documents.emplace_back(std::format("text/{}/{}.yaml", language, SpeciesTablesPackId), &names);
  }
  const YamlNode pack = manifest();
  for (const auto& [path, node] : documents) {
    if (node != nullptr && node->entries().empty()) {
      continue;
    }
    if (auto emitted = emitInto(files, path, node == nullptr ? pack : *node); !emitted) {
      return std::unexpected{emitted.error()};
    }
  }
  return files;
}

} // namespace dwe::assets
