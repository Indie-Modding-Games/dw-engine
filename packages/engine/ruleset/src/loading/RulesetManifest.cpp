#include "RulesetManifest.hpp"

#include <AssetId.hpp>
#include <FileSystem.hpp>
#include <PackManifest.hpp>
#include <RulesetMessages.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <cstddef>
#include <span>
#include <utility>

namespace dwe::ruleset {

namespace {

using assets::AssetId;
using assets::YamlReader;
using core::YamlNode;
using messages::formatMessage;

// The keys of a manifest.
constexpr std::string_view IdKey = "id";
constexpr std::string_view NameKey = "name";
constexpr std::string_view VersionKey = "version";
constexpr std::string_view DescriptionKey = "description";
constexpr std::string_view ExtendsKey = "extends";
constexpr std::string_view TablesKey = assets::RulesetTablesKey;
constexpr std::string_view SectionsKey = "sections";
constexpr std::string_view SectionsFromKey = "sections_from";
constexpr std::string_view ScriptsKey = "scripts";
constexpr std::string_view SectionPatchesKey = "section_patches";
constexpr std::string_view TablePatchesKey = "table_patches";

constexpr std::string_view ScriptExtension = ".lua";
constexpr char ManifestFolderSeparator = '/';

std::string_view manifestTextOf(std::span<const std::byte> bytes) {
  return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

// A ruleset id, a section name or a table role: one segment of an asset id.
bool isName(std::string_view text) {
  return !text.contains(ManifestFolderSeparator) && AssetId::parse(text).has_value();
}

void readInfo(YamlReader& reader, const YamlNode& root, std::string_view id, RulesetInfo& info) {
  const YamlNode& idNode = reader.field(root, IdKey);
  info.id = reader.text(idNode);
  if (reader.ok() && info.id != id) {
    reader.fail(idNode, formatMessage(messages::WrongId, id));
  }
  info.name = assets::readLocalizedText(reader, reader.field(root, NameKey));
  const YamlNode& version = reader.field(root, VersionKey);
  info.version = reader.text(version);
  if (reader.ok()) {
    if (auto parsed = assets::parseVersion(info.version); !parsed) {
      reader.fail(version, parsed.error().message);
    }
  }
  if (const YamlNode* description = root.find(DescriptionKey)) {
    info.description = assets::readLocalizedText(reader, *description);
  }
}

std::optional<std::string> readExtends(YamlReader& reader, const YamlNode& root) {
  const YamlNode* extends = root.find(ExtendsKey);
  if (extends == nullptr) {
    return std::nullopt;
  }
  std::string base = reader.text(*extends);
  if (reader.ok() && !isName(base)) {
    reader.fail(*extends, messages::BadExtends);
  }
  return base;
}

void readTable(YamlReader& reader, const core::YamlEntry& entry,
               const assets::VirtualFileSystem& vfs, Manifest& manifest) {
  if (!isName(entry.key)) {
    reader.fail(entry.value, formatMessage(messages::BadName, messages::TableRoleText, entry.key));
    return;
  }
  auto id = AssetId::parse(reader.text(entry.value));
  if (!reader.ok()) {
    return;
  }
  if (!id) {
    reader.fail(entry.value, formatMessage(messages::BadTable, entry.key, id.error().message));
  } else if (vfs.resolve(*id) == nullptr) {
    reader.fail(entry.value, formatMessage(messages::MissingTable, entry.key, id->str()));
  } else {
    manifest.tables.insert_or_assign(entry.key, std::move(*id));
  }
}

void readTables(YamlReader& reader, const YamlNode& root, const assets::VirtualFileSystem& vfs,
                Manifest& manifest) {
  const YamlNode* tables = root.find(TablesKey);
  if (tables == nullptr || !reader.ok()) {
    return;
  }
  if (!tables->isMapping()) {
    reader.fail(*tables, messages::TablesNotMapping);
    return;
  }
  for (const core::YamlEntry& entry : tables->entries()) {
    readTable(reader, entry, vfs, manifest);
  }
}

void readSections(YamlReader& reader, const YamlNode& root, Manifest& manifest) {
  for (const YamlNode& item : reader.sequence(reader.field(root, SectionsKey), SectionsKey)) {
    std::string name = reader.text(item);
    if (!reader.ok()) {
      return;
    }
    if (!isName(name) || name == ManifestLeaf) {
      reader.fail(item, formatMessage(messages::BadSection, name, ManifestLeaf));
    } else if (std::ranges::contains(manifest.sections, name)) {
      reader.fail(item, formatMessage(messages::RepeatedSection, name));
    } else {
      manifest.sections.push_back(std::move(name));
    }
  }
}

// sections_from: a mapping of a section to the ruleset whose folder has its file, so rulesets that
// extend different ones share one file.
void readSectionsFrom(YamlReader& reader, const YamlNode& root, Manifest& manifest) {
  const YamlNode* shared = root.find(SectionsFromKey);
  if (shared == nullptr) {
    return;
  }
  if (!shared->isMapping()) {
    reader.fail(*shared, messages::SectionsFromNotMapping);
    return;
  }
  for (const core::YamlEntry& entry : shared->entries()) {
    std::string owner = reader.text(entry.value);
    if (!reader.ok()) {
      return;
    }
    if (!isName(entry.key) || entry.key == ManifestLeaf) {
      reader.fail(entry.value, formatMessage(messages::BadSection, entry.key, ManifestLeaf));
    } else if (!isName(owner)) {
      reader.fail(entry.value, formatMessage(messages::BadSectionOwner, entry.key));
    } else if (std::ranges::contains(manifest.sections, entry.key)) {
      reader.fail(entry.value, formatMessage(messages::RepeatedSection, entry.key));
    } else {
      manifest.sectionsFrom.insert_or_assign(entry.key, std::move(owner));
    }
  }
}

void readScript(YamlReader& reader, const YamlNode& item, const assets::VirtualFileSystem& vfs,
                Manifest& manifest) {
  const std::string file = reader.text(item);
  if (!reader.ok()) {
    return;
  }
  auto id = assets::assetIdOfFile(rulesetPath(manifest.info.id, file));
  if (!file.ends_with(ScriptExtension) || file.contains(ManifestFolderSeparator) || !id) {
    reader.fail(item, formatMessage(messages::BadScript, file));
    return;
  }
  const assets::AssetSource* source = vfs.resolve(*id);
  if (source == nullptr || source->file.extension().string() != ScriptExtension) {
    reader.fail(item, formatMessage(messages::MissingScript, file));
    return;
  }
  manifest.scripts.push_back(std::move(*id));
}

void readScripts(YamlReader& reader, const YamlNode& root, const assets::VirtualFileSystem& vfs,
                 Manifest& manifest) {
  const YamlNode* scripts = root.find(ScriptsKey);
  if (scripts == nullptr || !reader.ok()) {
    return;
  }
  for (const YamlNode& item : reader.sequence(*scripts, ScriptsKey)) {
    readScript(reader, item, vfs, manifest);
  }
}

// section_patches and table_patches: lists of names, each once, a patched section not one the
// manifest defines whole.
void readPatches(YamlReader& reader, const YamlNode& root, std::string_view key,
                 std::vector<std::string>& names, const Manifest& manifest) {
  const YamlNode* list = root.find(key);
  if (list == nullptr || !reader.ok()) {
    return;
  }
  for (const YamlNode& item : reader.sequence(*list, key)) {
    std::string name = reader.text(item);
    if (!reader.ok()) {
      return;
    }
    const bool defined =
        key == SectionPatchesKey &&
        (std::ranges::contains(manifest.sections, name) || manifest.sectionsFrom.contains(name));
    if (!isName(name) || name == ManifestLeaf) {
      reader.fail(item, formatMessage(messages::BadSection, name, ManifestLeaf));
    } else if (std::ranges::contains(names, name) || defined) {
      reader.fail(item, formatMessage(messages::RepeatedSection, name));
    } else {
      names.push_back(std::move(name));
    }
  }
}

} // namespace

std::string rulesetPath(std::string_view id, std::string_view leaf) {
  std::string path{RulesFolder};
  path += ManifestFolderSeparator;
  path += id;
  path += ManifestFolderSeparator;
  path += leaf;
  return path;
}

core::Result<ParsedFile> readYamlAsset(const assets::VirtualFileSystem& vfs, const AssetId& id,
                                       std::string_view what) {
  const assets::AssetSource* source = vfs.resolve(id);
  if (source == nullptr) {
    return core::fail(formatMessage(messages::NotInPacks, what, id.str()));
  }
  std::string file = assets::pathText(source->file);
  auto bytes = vfs.read(id);
  if (!bytes) {
    return core::fail(formatMessage(messages::InFile, file, bytes.error().message));
  }
  auto node = core::parseYaml(manifestTextOf(*bytes));
  if (!node) {
    return core::fail(formatMessage(messages::InFile, file, node.error().message));
  }
  return ParsedFile{.file = std::move(file), .node = std::move(*node)};
}

core::Result<Manifest> readManifest(const assets::VirtualFileSystem& vfs, std::string_view id) {
  auto asset = manifestId(id);
  if (!asset) {
    return std::unexpected{asset.error()};
  }
  auto parsed = readYamlAsset(vfs, *asset, messages::RulesetText);
  if (!parsed) {
    return std::unexpected{parsed.error()};
  }
  const YamlNode& root = parsed->node;
  YamlReader reader;
  if (!reader.expectKeys(root, messages::ManifestText, {IdKey, NameKey, VersionKey, SectionsKey},
                         {DescriptionKey, ExtendsKey, TablesKey, SectionsFromKey, ScriptsKey,
                          SectionPatchesKey, TablePatchesKey})) {
    return std::unexpected{reader.error(parsed->file)};
  }
  Manifest manifest;
  readInfo(reader, root, id, manifest.info);
  manifest.extends = readExtends(reader, root);
  readTables(reader, root, vfs, manifest);
  readSections(reader, root, manifest);
  readSectionsFrom(reader, root, manifest);
  readScripts(reader, root, vfs, manifest);
  readPatches(reader, root, SectionPatchesKey, manifest.sectionPatches, manifest);
  readPatches(reader, root, TablePatchesKey, manifest.tablePatches, manifest);
  return reader.finish(std::move(manifest), parsed->file);
}

core::Result<AssetId> manifestId(std::string_view id) {
  if (!isName(id)) {
    return core::fail(formatMessage(messages::BadName, messages::RulesetIdText, id));
  }
  return AssetId::parse(rulesetPath(id, ManifestLeaf));
}

} // namespace dwe::ruleset
