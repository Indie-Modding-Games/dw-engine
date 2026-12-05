#include "validation/DocumentChecker.hpp"

#include <CoreYaml.hpp>
#include <FileSystem.hpp>

#include <format>
#include <map>

#include "asset_names.hpp"
#include "validate.hpp"
#include "validation/AssetReference.hpp"
#include "validation/BytesText.hpp"

namespace dwe::dwx::validation {

void DocumentChecker::check(const assets::AssetId& id, const assets::AssetSource& source) {
  const std::string file = assets::pathText(source.file);
  const PackSchemaRule* rule = matchRule(id, file);
  if (rule == nullptr) {
    return;
  }
  const core::JsonSchema* compiled = deps_.schemas.find(rule->schema, rule->manifest);
  const auto bytes = deps_.stack.read(source);
  if (compiled == nullptr || !bytes) {
    return;
  }
  const auto document = core::parseYaml(textOf(*bytes));
  if (!document) {
    return; // checkContent reports it
  }
  deps_.log.countDocument();
  const core::SchemaReport checked = compiled->check(*document);
  for (const core::SchemaProblem& problem : checked.problems) {
    deps_.log.add(file, problem.line, problem.column,
                  std::format("{}: {}", problem.path, problem.message));
  }
  checkAnnotations(id, file, checked);
  if (rule->schema == names::ContractSchema && checked.problems.empty()) {
    deps_.contracts.check(id, file, *document);
  }
  if (rule->schema == names::MapSchema) {
    warps_.check(id, file, *document);
  }
}

const PackSchemaRule* DocumentChecker::matchRule(const assets::AssetId& id,
                                                 const std::string& file) {
  std::map<std::string, const PackSchemaRule*> matches;
  for (const PackSchemaRule& rule : rules_) {
    if (assets::matchesIdPattern(rule.pattern, id)) {
      matches.try_emplace(rule.schema, &rule);
    }
  }
  if (matches.empty()) {
    deps_.log.add(file, 0, 0, "no schema rule of the packs matches this document");
    return nullptr;
  }
  if (matches.size() > 1) {
    std::string names;
    for (const auto& [name, rule] : matches) {
      names += std::format("{}{} ({})", names.empty() ? "" : ", ", name, rule->pattern);
    }
    deps_.log.add(file, 0, 0,
                  std::format("the rules of several schemas match this document: {}", names));
    return nullptr;
  }
  return matches.begin()->second;
}

void DocumentChecker::checkAnnotations(const assets::AssetId& id, const std::string& file,
                                       const core::SchemaReport& checked) {
  for (const core::SchemaAnnotation& annotation : checked.annotations) {
    if (annotation.keyword == EntryReferenceKeyword) {
      entries_.check(file, annotation);
    } else {
      checkAssetReference(id, file, annotation);
    }
  }
}

void DocumentChecker::checkAssetReference(const assets::AssetId& id, const std::string& file,
                                          const core::SchemaAnnotation& annotation) {
  const auto reference = referenceOf(annotation.annotation, annotation.value, id);
  if (!reference) {
    deps_.log.add(file, annotation.line, annotation.column,
                  std::format("{}: '{}' is not a reference to an asset: {}", annotation.path,
                              annotation.value, reference.error().message));
    return;
  }
  if (auto missing = deps_.references.follow(*reference); !missing.empty()) {
    deps_.log.add(file, annotation.line, annotation.column,
                  std::format("{}: '{}' {}", annotation.path, annotation.value, missing));
  }
}

} // namespace dwe::dwx::validation
