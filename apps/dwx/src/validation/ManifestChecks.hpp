#pragma once

#include <VirtualFileSystem.hpp>

#include <string>
#include <vector>

#include "validation/SchemaCatalog.hpp"
#include "validation/ValidationLog.hpp"

namespace dwe::dwx::validation {

// A schema rule of a mounted pack.
struct PackSchemaRule {
  std::string schema;
  std::string pattern;
  std::string manifest; // the pack.yaml that has the rule
};

// Each pack.yaml against pack.schema.json and the engine's Lua API. Returns the schema rules of
// every pack, which apply to the whole stack. The grammar of api is the manifest reader's, so a
// pack with a malformed one does not even mount.
std::vector<PackSchemaRule> checkManifests(const assets::VirtualFileSystem& stack,
                                           SchemaCatalog& schemas, ValidationLog& log);

} // namespace dwe::dwx::validation
