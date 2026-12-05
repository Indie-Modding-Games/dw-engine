#include "validation/ManifestChecks.hpp"

#include <AssetsLuaApi.hpp>
#include <CoreYaml.hpp>
#include <PackManifest.hpp>

#include <format>
#include <string_view>

#include "validate.hpp"
#include "validation/BytesText.hpp"

namespace dwe::dwx::validation {

namespace {

constexpr std::string_view ManifestFile = "pack.yaml";

// The pack's Lua API and, for a mod, its layer.
void checkPackRights(const assets::MountedPack& pack, const std::vector<std::string>& scripted,
                     const std::string& manifest, ValidationLog& log) {
  // A mod of data only still mounts without `api` (the game warns), so it is no problem.
  if (auto api = assets::mayLeaveOutApi(pack, scripted) ? core::Result<void>{}
                                                        : assets::checkPackApi(pack.manifest);
      !api) {
    log.add(manifest, 0, 0, api.error().message);
  }
  if (pack.origin == assets::PackOrigin::Mod) {
    if (auto layer = assets::checkModLayer(pack.manifest); !layer) {
      log.add(manifest, 0, 0, layer.error().message);
    }
  }
}

void appendRules(const assets::MountedPack& pack, const std::string& manifest,
                 std::vector<PackSchemaRule>& rules) {
  for (const assets::SchemaRule& rule : pack.manifest.schemas) {
    for (const std::string& pattern : rule.ids) {
      rules.push_back({.schema = rule.schema, .pattern = pattern, .manifest = manifest});
    }
  }
}

// The pack.yaml against its schema, read through the pack's own file system, which may be an
// archive rather than the disk.
void checkManifestDocument(const assets::MountedPack& pack, const std::string& manifest,
                           SchemaCatalog& schemas, ValidationLog& log) {
  const core::JsonSchema* manifestSchema = schemas.find(ManifestSchema, manifest);
  if (manifestSchema == nullptr) {
    return;
  }
  const auto bytes = pack.fileSystem->readFile(pack.root / ManifestFile);
  if (!bytes) {
    log.add(manifest, 0, 0, std::format("cannot be read: {}", bytes.error().message));
    return;
  }
  const auto document = core::parseYaml(textOf(*bytes));
  if (!document) {
    log.add(manifest, 0, 0, document.error().message);
    return;
  }
  log.countDocument();
  for (const core::SchemaProblem& problem : manifestSchema->check(*document).problems) {
    log.add(manifest, problem.line, problem.column,
            std::format("{}: {}", problem.path, problem.message));
  }
}

} // namespace

std::vector<PackSchemaRule> checkManifests(const assets::VirtualFileSystem& stack,
                                           SchemaCatalog& schemas, ValidationLog& log) {
  const std::vector<std::string> scripted = assets::packsWithLua(stack);
  std::vector<PackSchemaRule> rules;
  for (const assets::MountedPack& pack : stack.packs()) {
    const std::string manifest = assets::pathText(pack.root / ManifestFile);
    checkPackRights(pack, scripted, manifest, log);
    appendRules(pack, manifest, rules);
    checkManifestDocument(pack, manifest, schemas, log);
  }
  return rules;
}

} // namespace dwe::dwx::validation
