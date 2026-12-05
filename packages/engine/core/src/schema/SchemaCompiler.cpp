#include "schema/SchemaCompiler.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <utility>

#include "schema/SchemaKeyword.hpp"
#include "schema/SchemaReferences.hpp"
#include "schema/SchemaScalars.hpp"

namespace dwe::core {

namespace {

constexpr std::array<std::string_view, 6> IgnoredKeywords = {"title",      "description", "default",
                                                             "deprecated", "$schema",     "$id"};
constexpr std::string_view DefsPrefix = "#/$defs/";

} // namespace

Result<CompiledSchema> SchemaCompiler::compile() {
  nodes_.emplace_back();
  if (!root_->isMapping()) {
    return fail("#: a schema must be a mapping");
  }
  if (auto defined = compileDefinitions(); !defined) {
    return std::unexpected{defined.error()};
  }
  if (auto compiled = compileInto(0, *root_, "#"); !compiled) {
    return std::unexpected{compiled.error()};
  }
  if (auto acyclic = checkReferenceCycles(nodes_); !acyclic) {
    return std::unexpected{acyclic.error()};
  }
  return CompiledSchema{.nodes = std::move(nodes_), .patterns = std::move(patterns_)};
}

Result<void> SchemaCompiler::compileDefinitions() {
  const YamlNode* defs = root_->find("$defs");
  if (defs == nullptr) {
    return {};
  }
  if (!defs->isMapping()) {
    return fail("#/$defs: must be a mapping");
  }
  std::vector<std::pair<std::size_t, const YamlEntry*>> definitions;
  for (const YamlEntry& entry : defs->entries()) {
    definitions.emplace_back(nodes_.size(), &entry);
    definitionIndexes_.emplace(entry.key, nodes_.size());
    nodes_.emplace_back();
  }
  for (const auto& [index, entry] : definitions) {
    if (auto compiled = compileInto(index, entry->value, std::format("#/$defs/{}", entry->key));
        !compiled) {
      return compiled;
    }
  }
  return {};
}

Result<std::size_t> SchemaCompiler::compileNew(const YamlNode& schema, const std::string& path) {
  const std::size_t index = nodes_.size();
  nodes_.emplace_back();
  if (auto compiled = compileInto(index, schema, path); !compiled) {
    return std::unexpected{compiled.error()};
  }
  return index;
}

std::size_t SchemaCompiler::addPattern(SchemaPattern pattern) {
  patterns_.push_back(std::move(pattern));
  return patterns_.size() - 1;
}

Result<std::size_t> SchemaCompiler::readReference(const YamlNode& value,
                                                  const std::string& path) const {
  if (value.isScalar() && value.text() == "#") {
    return std::size_t{0};
  }
  if (value.isScalar() && value.text().starts_with(DefsPrefix)) {
    const auto found = definitionIndexes_.find(value.text().substr(DefsPrefix.size()));
    if (found != definitionIndexes_.end()) {
      return found->second;
    }
    return fail(std::format("{}: no definition '{}'", path, value.text()));
  }
  return fail(
      std::format("{}: only references to '#' and '{}<name>' are supported", path, DefsPrefix));
}

Result<void> SchemaCompiler::compileInto(std::size_t index, const YamlNode& schema,
                                         const std::string& path) {
  if (!schema.isMapping()) {
    return fail(std::format("{}: a schema must be a mapping", path));
  }
  SchemaNode node;
  for (const YamlEntry& entry : schema.entries()) {
    auto read = readKeyword(node, entry, path);
    if (!read) {
      return read;
    }
  }
  nodes_[index] = std::move(node);
  return {};
}

Result<void> SchemaCompiler::readAnnotation(SchemaNode& node, const YamlEntry& entry,
                                            const std::string& path) {
  if (!entry.value.isScalar() || scalarType(entry.value) != ScalarType::String) {
    return fail(std::format("{}: must be a string", path));
  }
  node.annotations.emplace_back(entry.key, entry.value.text());
  return {};
}

Result<void> SchemaCompiler::readKeyword(SchemaNode& node, const YamlEntry& entry,
                                         const std::string& schemaPath) {
  const std::string& key = entry.key;
  const std::string path = std::format("{}/{}", schemaPath, key);
  if (std::ranges::contains(IgnoredKeywords, key)) {
    return {};
  }
  if (std::ranges::contains(annotationKeywords_, key)) {
    return readAnnotation(node, entry, path);
  }
  if (key == "$defs") {
    return schemaPath == "#" ? Result<void>{}
                             : fail(std::format("{}: $defs is only supported at the root", path));
  }
  const Keyword* keyword = findKeyword(key);
  if (keyword == nullptr) {
    return fail(std::format("{}: the keyword '{}' is not supported", schemaPath, key));
  }
  return keyword->read(KeywordInput{
      .compiler = *this, .node = node, .key = key, .value = entry.value, .path = path});
}

} // namespace dwe::core
