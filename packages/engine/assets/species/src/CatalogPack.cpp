#include <CatalogPack.hpp>
#include <OriginalTables.hpp>
#include <dwe/assets/content_id.hpp>
#include <dwe/assets/lua_api.hpp>
#include <dwe/core/yaml.hpp>

#include <format>
#include <vector>

namespace dwe::species {

namespace {

using core::YamlNode;

constexpr std::string_view BaseVersion = "0.1.0";
constexpr std::string_view NamesBlock = "digimon_names";

YamlNode quotedText(std::string_view text) {
  return YamlNode::scalar(std::string{text}, YamlNode::ScalarStyle::Quoted);
}

YamlNode schema(std::string_view path) {
  YamlNode list = YamlNode::sequence();
  list.append(quotedText(path));
  return list;
}

YamlNode manifest() {
  YamlNode root = YamlNode::mapping();
  root.set("id", quotedText(CatalogPackId));
  root.set("version", quotedText(BaseVersion));
  root.set("layer", quotedText("base"));
  root.set("api", quotedText(std::format("{}.{}", assets::SupportedLuaApi.major,
                                         assets::SupportedLuaApi.minor)));
  YamlNode name = YamlNode::mapping();
  name.set("en", quotedText("Species of the disc"));
  root.set("name", std::move(name));
  YamlNode base = YamlNode::mapping();
  base.set("id", quotedText("base"));
  base.set("min_version", quotedText(BaseVersion));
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

core::Result<void> emitInto(CatalogPackFiles& files, std::string path, const YamlNode& node) {
  auto text = core::emitYaml(node);
  if (!text) {
    return std::unexpected{text.error()};
  }
  files.insert_or_assign(std::move(path), std::move(*text));
  return {};
}

} // namespace

std::string speciesNameKey(std::string_view contentId) {
  if (auto id = assets::ContentId::parse(contentId); id && id->isNamespaced()) {
    return std::format("{}.{}.{}", id->packNamespace(), NamesBlock, id->name());
  }
  return std::format("{}.{}.{}", CatalogPackId, NamesBlock, contentId);
}

core::Result<CatalogPackFiles> catalogPackFiles(const SpeciesCatalog& catalog) {
  std::vector<OriginalSpecies> original;
  for (const CatalogSpecies& species : catalog.species()) {
    if (species.original) {
      original.push_back(*species.original);
    }
  }
  CatalogPackFiles files;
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
    documents.emplace_back(std::format("text/{}/{}.yaml", language, CatalogPackId), &names);
  }
  const YamlNode pack = manifest();
  for (const auto& [path, node] : documents) {
    if (auto emitted = emitInto(files, path, node == nullptr ? pack : *node); !emitted) {
      return std::unexpected{emitted.error()};
    }
  }
  return files;
}

} // namespace dwe::species
