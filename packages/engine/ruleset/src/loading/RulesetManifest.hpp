#pragma once

#include <AssetId.hpp>
#include <CoreError.hpp>
#include <CoreYaml.hpp>
#include <Ruleset.hpp>
#include <VirtualFileSystem.hpp>

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::ruleset {

// A YAML document of the packs, parsed, and the file it came from.
struct ParsedFile {
  std::string file;
  core::YamlNode node;
};

// What one manifest says, before its `extends` is followed.
struct Manifest {
  RulesetInfo info;
  std::optional<std::string> extends;
  std::map<std::string, assets::AssetId, std::less<>> tables;
  std::vector<std::string> sections;
  // Sections whose file is in another ruleset's folder (sections_from): section -> that ruleset.
  std::map<std::string, std::string, std::less<>> sectionsFrom;
  std::vector<assets::AssetId> scripts;
  // Sections it changes key by key on top of the one its chain gives (section_patches).
  std::vector<std::string> sectionPatches;
  // Table roles whose entries it changes field by field (table_patches).
  std::vector<std::string> tablePatches;
};

// The path of a file of a ruleset's folder, from the pack's root: rules/<id>/<leaf>.
std::string rulesetPath(std::string_view id, std::string_view leaf);

// Reads and parses a YAML asset of the packs; `what` names it in the errors.
core::Result<ParsedFile> readYamlAsset(const assets::VirtualFileSystem& vfs,
                                       const assets::AssetId& id, std::string_view what);

// Reads the manifest of a ruleset (rules/<id>/ruleset.yaml), without following its `extends`.
core::Result<Manifest> readManifest(const assets::VirtualFileSystem& vfs, std::string_view id);

} // namespace dwe::ruleset
