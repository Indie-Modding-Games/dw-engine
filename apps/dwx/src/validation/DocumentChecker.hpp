#pragma once

#include <AssetId.hpp>
#include <JsonSchema.hpp>
#include <VirtualFileSystem.hpp>

#include <string>
#include <utility>
#include <vector>

#include "validation/ContractChecker.hpp"
#include "validation/EntryReferenceChecker.hpp"
#include "validation/ManifestChecks.hpp"
#include "validation/ReferenceChecker.hpp"
#include "validation/SchemaCatalog.hpp"
#include "validation/ValidationLog.hpp"
#include "validation/WarpChecker.hpp"

namespace dwe::dwx::validation {

// What the document checks share with the rest of the validation.
struct DocumentCheckDeps {
  const assets::VirtualFileSystem& stack;
  SchemaCatalog& schemas;
  ReferenceChecker& references;
  ContractChecker& contracts;
  ValidationLog& log;
};

// A YAML document: the one schema its id matches, the references it makes and, for a contract,
// its model, for a map, its warps.
class DocumentChecker {
public:
  DocumentChecker(DocumentCheckDeps deps, std::vector<PackSchemaRule> rules)
      : deps_(deps), rules_(std::move(rules)), entries_(deps.stack, deps.log),
        warps_(deps.stack, deps.log) {}

  void check(const assets::AssetId& id, const assets::AssetSource& source);

private:
  // The one rule that matches a document; nullptr after reporting none or several.
  const PackSchemaRule* matchRule(const assets::AssetId& id, const std::string& file);
  void checkAnnotations(const assets::AssetId& id, const std::string& file,
                        const core::SchemaReport& checked);
  void checkAssetReference(const assets::AssetId& id, const std::string& file,
                           const core::SchemaAnnotation& annotation);

  DocumentCheckDeps deps_;
  std::vector<PackSchemaRule> rules_;
  EntryReferenceChecker entries_;
  WarpChecker warps_;
};

} // namespace dwe::dwx::validation
