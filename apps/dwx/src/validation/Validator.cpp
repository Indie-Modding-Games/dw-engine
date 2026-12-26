#include "validation/Validator.hpp"

#include <AssetsAmbience.hpp>
#include <AssetsContentCheck.hpp>
#include <AssetsMapPatch.hpp>
#include <TextTable.hpp>

#include <algorithm>
#include <format>
#include <functional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "map_reach.hpp"
#include "messages.hpp"
#include "validation/AssetReference.hpp"
#include "validation/ManifestChecks.hpp"
#include "validation/RulesetChecks.hpp"

namespace dwe::dwx::validation {

ValidationReport Validator::run() {
  const std::vector<assets::AssetId> ids = stack_->ids();
  countInventory(ids);
  DocumentChecker documents{{.stack = *stack_,
                             .schemas = schemas_,
                             .references = references_,
                             .contracts = contracts_,
                             .log = log_},
                            checkManifests(*stack_, schemas_, log_)};
  for (const assets::AssetId& id : ids) {
    checkAsset(documents, id);
  }
  checkLoading();
  checkReach();
  return log_.finish();
}

void Validator::countInventory(std::span<const assets::AssetId> ids) {
  std::set<std::string, std::less<>> made;
  for (const assets::MountedPack& pack : stack_->packs()) {
    if (pack.owner != nullptr) {
      made.insert(pack.manifest.id);
    }
  }
  const auto assetCount = std::ranges::count_if(
      ids, [&](const assets::AssetId& id) { return !made.contains(stack_->resolve(id)->packId); });
  log_.countInventory(stack_->packs().size() - made.size(), static_cast<std::size_t>(assetCount));
}

void Validator::checkAsset(DocumentChecker& documents, const assets::AssetId& id) {
  const assets::AssetSource& source = *stack_->resolve(id);
  if (referenceOnly_.contains(source.packId)) {
    return;
  }
  const std::string extension = extensionOf(source);
  if (extension == "yaml" && (assets::isMapPatchId(id) || id.str() == assets::AmbienceId)) {
    // Every pack's patch of a map applies, not only the one on top (map_patch.hpp), and so does
    // every pack's ambience (AssetsAmbience.hpp).
    for (const assets::AssetSource& patch : stack_->sources(id)) {
      documents.check(id, patch);
    }
  } else if (extension == "yaml") {
    documents.check(id, source);
  } else if (extension == "glb" || extension == "gltf") {
    references_.checkModelFiles(id, source);
  } else if (extension == "lua") {
    lua_.check(id, source);
  }
  references_.checkMetadata(id, source);
  contracts_.checkExists(id, source);
}

void Validator::checkLoading() {
  for (assets::ContentProblem& problem : assets::checkContent(*stack_)) {
    log_.add(problem.file, 0, 0,
             std::format("the engine cannot load {}: {}", problem.id.str(), problem.message));
  }
  for (assets::ContentProblem& problem : assets::checkTranslations(*stack_)) {
    log_.add(problem.file, 0, 0,
             std::format(messages::TranslationProblem, problem.id.str(), problem.message));
  }
  for (assets::SourcesLockProblem& problem : assets::checkSourcesLocks(*stack_)) {
    log_.add(std::move(problem.file), 0, 0, std::move(problem.message));
  }
  checkRulesets(*stack_, log_);
}

void Validator::checkReach() {
  auto maps = auditStackReach(*stack_);
  if (!maps) {
    return; // checkContent reports the tables it could not read
  }
  for (const MapReach& map : *maps) {
    for (const ReachFinding& finding : map.findings) {
      log_.warn({.file = map.file, .message = reachMessage(map.map, finding)});
    }
  }
}

} // namespace dwe::dwx::validation
