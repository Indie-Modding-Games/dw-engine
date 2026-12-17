#include <AssetId.hpp>
#include <CoreYaml.hpp>
#include <FileSystem.hpp>
#include <GameClock.hpp>
#include <PackManifest.hpp>
#include <Ruleset.hpp>
#include <RulesetMessages.hpp>
#include <RulesetPatches.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <map>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "loading/RulesetManifest.hpp"

namespace dwe::ruleset {

namespace {

using assets::AssetId;
using assets::YamlReader;
using core::YamlNode;
using messages::formatMessage;

constexpr char RulesetPathSeparator = '.';

std::vector<std::string_view> keysOf(std::string_view path) {
  std::vector<std::string_view> keys;
  for (const auto part : std::views::split(path, RulesetPathSeparator)) {
    keys.emplace_back(part);
  }
  return keys;
}

std::optional<std::size_t> indexOf(std::string_view key) {
  std::size_t index = 0;
  const auto [end, error] = std::from_chars(key.data(), key.data() + key.size(), index);
  if (error != std::errc{} || end != key.data() + key.size()) {
    return std::nullopt;
  }
  return index;
}

const YamlNode* childOf(const YamlNode& node, std::string_view key) {
  if (node.isMapping()) {
    return node.find(key);
  }
  if (node.isSequence()) {
    const auto index = indexOf(key);
    return index && *index < node.items().size() ? &node.items()[*index] : nullptr;
  }
  return nullptr;
}

YamlNode withItem(const YamlNode& sequence, std::size_t index, const YamlNode& item) {
  YamlNode copy = YamlNode::sequence();
  for (std::size_t at = 0; at < sequence.items().size(); ++at) {
    copy.append(at == index ? item : sequence.items()[at]);
  }
  return copy;
}

// A copy of `node` with the value at `keys` replaced.
core::Result<YamlNode> withValue(const YamlNode& node, std::span<const std::string_view> keys,
                                 YamlNode value) {
  if (keys.empty()) {
    return value;
  }
  const YamlNode* next = childOf(node, keys.front());
  if (next == nullptr) {
    return core::fail(formatMessage(messages::NoKey, keys.front()));
  }
  auto inner = withValue(*next, keys.subspan(1), std::move(value));
  if (!inner) {
    return std::unexpected{inner.error()};
  }
  if (node.isSequence()) {
    return withItem(node, indexOf(keys.front()).value_or(0), *inner);
  }
  YamlNode copy = node;
  copy.set(std::string{keys.front()}, std::move(*inner));
  return copy;
}

// A ruleset as loadChain builds it, before loadRuleset makes it a Ruleset.
struct RulesetParts {
  RulesetInfo info;
  std::map<std::string, Section, std::less<>> sections;
  std::map<std::string, AssetId, std::less<>> tables;
  std::vector<AssetId> scripts;
  std::vector<TablePatch> tablePatches;
};

core::Result<ParsedFile> readPatch(const assets::VirtualFileSystem& vfs, std::string_view owner,
                                   std::string_view folder, std::string_view name) {
  std::string leaf{folder};
  leaf += '/';
  leaf += name;
  auto asset = AssetId::parse(rulesetPath(owner, leaf));
  if (!asset) {
    return std::unexpected{asset.error()};
  }
  return readYamlAsset(vfs, *asset, messages::SectionText);
}

// The manifest's section patches over the sections of its chain, and its table patches after
// those of the rulesets it extends.
core::Result<void> addPatches(const assets::VirtualFileSystem& vfs, const Manifest& manifest,
                              RulesetParts& parts) {
  for (const std::string& name : manifest.sectionPatches) {
    const auto base = parts.sections.find(name);
    if (base == parts.sections.end()) {
      return core::fail(formatMessage(messages::PatchWithoutBase, name));
    }
    auto patch = readPatch(vfs, manifest.info.id, SectionPatchesFolder, name);
    if (!patch) {
      return std::unexpected{patch.error()};
    }
    base->second.node = mergeYaml(base->second.node, patch->node);
    base->second.file = formatMessage(messages::PatchedFile, base->second.file, patch->file);
    base->second.patched = true;
  }
  for (const std::string& role : manifest.tablePatches) {
    if (!std::ranges::contains(PatchableTableRoles, role)) {
      return core::fail(formatMessage(messages::BadPatchRole, role));
    }
    auto patch = readPatch(vfs, manifest.info.id, TablePatchesFolder, role);
    if (!patch) {
      return std::unexpected{patch.error()};
    }
    parts.tablePatches.push_back(TablePatch{.role = role,
                                            .owner = manifest.info.id,
                                            .file = std::move(patch->file),
                                            .node = std::move(patch->node)});
  }
  return {};
}

core::Result<void> addSection(const assets::VirtualFileSystem& vfs, const std::string& name,
                              const std::string& folder, RulesetParts& parts) {
  auto asset = AssetId::parse(rulesetPath(folder, name));
  if (!asset) {
    return std::unexpected{asset.error()};
  }
  auto parsed = readYamlAsset(vfs, *asset, messages::SectionText);
  if (!parsed) {
    return std::unexpected{parsed.error()};
  }
  parts.sections.insert_or_assign(name, Section{.name = name,
                                                .owner = folder,
                                                .file = std::move(parsed->file),
                                                .node = std::move(parsed->node)});
  return {};
}

core::Result<void> addSections(const assets::VirtualFileSystem& vfs, const Manifest& manifest,
                               RulesetParts& parts) {
  for (const std::string& name : manifest.sections) {
    if (auto added = addSection(vfs, name, manifest.info.id, parts); !added) {
      return added;
    }
  }
  for (const auto& [name, folder] : manifest.sectionsFrom) {
    if (auto added = addSection(vfs, name, folder, parts); !added) {
      return added;
    }
  }
  return {};
}

// Puts this manifest's parts over those of the ruleset it extends.
core::Result<void> addManifest(const assets::VirtualFileSystem& vfs, Manifest manifest,
                               RulesetParts& parts) {
  for (auto& [role, table] : manifest.tables) {
    parts.tables.insert_or_assign(role, std::move(table));
  }
  if (auto added = addSections(vfs, manifest, parts); !added) {
    return added;
  }
  if (auto added = addPatches(vfs, manifest, parts); !added) {
    return added;
  }
  parts.scripts.insert(parts.scripts.end(), manifest.scripts.begin(), manifest.scripts.end());
  std::vector<std::string> extended = std::move(parts.info.chain);
  parts.info = std::move(manifest.info);
  parts.info.chain.push_back(parts.info.id);
  parts.info.chain.insert(parts.info.chain.end(), extended.begin(), extended.end());
  return {};
}

core::Result<void> checkChain(std::string_view id, const std::vector<std::string>& chain) {
  if (std::ranges::contains(chain, id)) {
    return core::fail(formatMessage(messages::ExtendsCycle, id, chain.back()));
  }
  if (chain.size() >= MaxExtendsDepth) {
    return core::fail(formatMessage(messages::ExtendsTooDeep, chain.front(), MaxExtendsDepth));
  }
  return {};
}

core::Result<RulesetParts> loadChain(const assets::VirtualFileSystem& vfs, std::string_view id,
                                     std::vector<std::string>& chain) {
  if (auto checked = checkChain(id, chain); !checked) {
    return std::unexpected{checked.error()};
  }
  chain.emplace_back(id);
  auto manifest = readManifest(vfs, id);
  if (!manifest) {
    return std::unexpected{manifest.error()};
  }
  RulesetParts parts;
  if (manifest->extends) {
    auto base = loadChain(vfs, *manifest->extends, chain);
    if (!base) {
      return std::unexpected{base.error()};
    }
    parts = std::move(*base);
  }
  if (auto added = addManifest(vfs, std::move(*manifest), parts); !added) {
    return std::unexpected{added.error()};
  }
  return parts;
}

} // namespace

core::Error Section::error(const YamlNode& at, std::string_view problem) const {
  return core::Error{formatMessage(messages::AtNode, file, at.line(), at.column(), problem)};
}

const Section* Ruleset::section(std::string_view name) const {
  const auto found = sections_.find(name);
  return found == sections_.end() ? nullptr : &found->second;
}

core::Result<const Section*> Ruleset::requireSection(std::string_view name) const {
  if (const Section* found = section(name)) {
    return found;
  }
  return core::fail(formatMessage(messages::NoSection, info_.id, name));
}

std::span<const TablePatch> Ruleset::tablePatches(std::string_view role) const {
  const auto first = std::ranges::find(tablePatches_, role, &TablePatch::role);
  const auto last = std::find_if(first, tablePatches_.end(),
                                 [role](const TablePatch& patch) { return patch.role != role; });
  return {first, last};
}

const AssetId* Ruleset::table(std::string_view role) const {
  const auto found = tables_.find(role);
  return found == tables_.end() ? nullptr : &found->second;
}

core::Result<void> Ruleset::setValue(std::string_view section, std::string_view path,
                                     std::string_view yaml) {
  const auto found = sections_.find(section);
  if (found == sections_.end()) {
    return core::fail(formatMessage(messages::NoSection, info_.id, section));
  }
  auto value = core::parseYaml(yaml);
  if (!value) {
    return core::fail(formatMessage(messages::AtPath, section, path, value.error().message));
  }
  auto node = withValue(found->second.node, keysOf(path), std::move(*value));
  if (!node) {
    return core::fail(formatMessage(messages::AtPath, section, path, node.error().message));
  }
  found->second.node = std::move(*node);
  return {};
}

const YamlNode* findValue(const YamlNode& root, std::string_view path) {
  const YamlNode* node = &root;
  for (const std::string_view key : keysOf(path)) {
    node = childOf(*node, key);
    if (node == nullptr) {
      return nullptr;
    }
  }
  return node;
}

Quirks readQuirks(YamlReader& reader, const YamlNode& node,
                  std::initializer_list<std::string_view> names) {
  Quirks quirks;
  if (!reader.expectKeys(node, messages::QuirksText, names)) {
    return quirks;
  }
  for (const std::string_view name : names) {
    quirks.flags_.insert_or_assign(std::string{name}, reader.boolean(reader.field(node, name)));
  }
  return quirks;
}

core::Result<Ruleset> loadRuleset(const assets::VirtualFileSystem& vfs, std::string_view id,
                                  const SectionChecks& checks) {
  std::vector<std::string> chain;
  auto parts = loadChain(vfs, id, chain);
  if (!parts) {
    return std::unexpected{parts.error()};
  }
  Ruleset ruleset;
  ruleset.info_ = std::move(parts->info);
  ruleset.sections_ = std::move(parts->sections);
  ruleset.tables_ = std::move(parts->tables);
  ruleset.scripts_ = std::move(parts->scripts);
  ruleset.tablePatches_ = std::move(parts->tablePatches);
  std::ranges::stable_sort(ruleset.tablePatches_, {}, &TablePatch::role);
  if (auto checked = checkRuleset(ruleset, checks); !checked) {
    return std::unexpected{checked.error()};
  }
  return ruleset;
}

core::Result<void> checkRuleset(const Ruleset& ruleset, const SectionChecks& checks) {
  if (const Section* clock = ruleset.section(ClockSection)) {
    if (auto read = readClockRules(*clock); !read) {
      return std::unexpected{read.error()};
    }
  }
  for (const auto& [name, check] : checks) {
    const Section* section = ruleset.section(name);
    if (section == nullptr) {
      continue;
    }
    if (auto checked = check(*section); !checked) {
      return checked;
    }
  }
  return {};
}

} // namespace dwe::ruleset
