#include <AssetsTableKinds.hpp>
#include <CoreYaml.hpp>
#include <RulesetMessages.hpp>
#include <RulesetPatches.hpp>

#include <algorithm>
#include <array>
#include <optional>
#include <set>
#include <string>
#include <utility>

namespace dwe::ruleset {

namespace {

using core::YamlNode;
using messages::formatMessage;

constexpr std::array<std::string_view, 3> ItemKeys{"id", "map", "item"};

const YamlNode* keyOf(const YamlNode& item, std::string_view key) {
  const YamlNode* value = item.isMapping() ? item.find(key) : nullptr;
  return value != nullptr && value->isScalar() ? value : nullptr;
}

// The key every item of both sequences carries, unique in base.
std::optional<std::string_view> sharedKey(const YamlNode& base, const YamlNode& patch) {
  if (base.items().empty() || patch.items().empty()) {
    return std::nullopt;
  }
  for (const std::string_view key : ItemKeys) {
    const auto carries = [key](const YamlNode& item) { return keyOf(item, key) != nullptr; };
    if (!std::ranges::all_of(base.items(), carries) ||
        !std::ranges::all_of(patch.items(), carries)) {
      continue;
    }
    std::set<std::string, std::less<>> seen;
    const bool unique = std::ranges::all_of(base.items(), [&](const YamlNode& item) {
      return seen.insert(keyOf(item, key)->text()).second;
    });
    return unique ? std::optional{key} : std::nullopt;
  }
  return std::nullopt;
}

YamlNode mergeMappings(const YamlNode& base, const YamlNode& patch) {
  YamlNode merged = YamlNode::mapping();
  for (const core::YamlEntry& entry : base.entries()) {
    const YamlNode* changed = patch.find(entry.key);
    merged.set(entry.key, changed != nullptr ? mergeYaml(entry.value, *changed) : entry.value);
  }
  for (const core::YamlEntry& entry : patch.entries()) {
    if (base.find(entry.key) == nullptr) {
      merged.set(entry.key, entry.value);
    }
  }
  return merged;
}

const YamlNode* itemWith(const YamlNode& sequence, std::string_view key, std::string_view value) {
  const auto found = std::ranges::find_if(
      sequence.items(), [&](const YamlNode& item) { return keyOf(item, key)->text() == value; });
  return found == sequence.items().end() ? nullptr : &*found;
}

YamlNode mergeKeyed(const YamlNode& base, const YamlNode& patch, std::string_view key) {
  YamlNode merged = YamlNode::sequence();
  for (const YamlNode& item : base.items()) {
    const YamlNode* changed = itemWith(patch, key, keyOf(item, key)->text());
    merged.append(changed != nullptr ? mergeYaml(item, *changed) : item);
  }
  for (const YamlNode& item : patch.items()) {
    if (itemWith(base, key, keyOf(item, key)->text()) == nullptr) {
      merged.append(item);
    }
  }
  return merged;
}

const assets::TableKind* kindOf(std::string_view role) {
  const auto kinds = assets::composedTableKinds();
  const auto found = std::ranges::find(kinds, role, &assets::TableKind::role);
  return found == kinds.end() ? nullptr : &*found;
}

core::Error patchError(const TablePatch& patch, const YamlNode& at, std::string_view problem) {
  return core::Error{formatMessage(messages::AtNode, patch.file, at.line(), at.column(), problem)};
}

core::Result<YamlNode> patchSection(const YamlNode& rows, const YamlNode& changes,
                                    const assets::EntrySection& section, const TablePatch& patch) {
  if (!changes.isSequence()) {
    return std::unexpected{patchError(patch, changes, messages::PatchRowsNotList)};
  }
  YamlNode patched = rows;
  for (const YamlNode& change : changes.items()) {
    const YamlNode* key = keyOf(change, section.entryKey);
    if (key == nullptr) {
      return std::unexpected{
          patchError(patch, change, formatMessage(messages::PatchRowWithoutKey, section.entryKey))};
    }
    if (change.find(assets::EntryIndexKey) != nullptr) {
      return std::unexpected{patchError(patch, change, messages::PatchRowIndex)};
    }
    if (itemWith(patched, section.entryKey, key->text()) == nullptr) {
      return std::unexpected{patchError(
          patch, change, formatMessage(messages::PatchUnknownEntry, key->text(), patch.role))};
    }
    YamlNode one = YamlNode::sequence();
    one.append(change);
    patched = mergeKeyed(patched, one, section.entryKey);
  }
  return patched;
}

template <typename Table>
core::Result<Table> parsedText(const assets::VirtualFileSystem& vfs, const Ruleset& ruleset,
                               std::string_view role, auto parse) {
  auto composed = readRulesetTableText(vfs, ruleset, role);
  if (!composed) {
    return std::unexpected{composed.error()};
  }
  return parse(*composed);
}

} // namespace

YamlNode mergeYaml(const YamlNode& base, const YamlNode& patch) {
  if (base.isMapping() && patch.isMapping()) {
    return mergeMappings(base, patch);
  }
  if (base.isSequence() && patch.isSequence()) {
    if (const auto key = sharedKey(base, patch)) {
      return mergeKeyed(base, patch, *key);
    }
  }
  return patch;
}

core::Result<YamlNode> patchTable(const YamlNode& table, const TablePatch& patch,
                                  const assets::TableComposition& composition) {
  if (!patch.node.isMapping() || !table.isMapping()) {
    return std::unexpected{patchError(patch, patch.node, messages::PatchNotMapping)};
  }
  YamlNode patched = table;
  for (const core::YamlEntry& entry : patch.node.entries()) {
    const auto section =
        std::ranges::find(composition.sections, entry.key, &assets::EntrySection::section);
    const YamlNode* rows = table.find(entry.key);
    if (section == composition.sections.end() || rows == nullptr) {
      return std::unexpected{patchError(
          patch, entry.value, formatMessage(messages::PatchUnknownSection, entry.key, patch.role))};
    }
    auto changed = patchSection(*rows, entry.value, *section, patch);
    if (!changed) {
      return std::unexpected{changed.error()};
    }
    patched.set(entry.key, std::move(*changed));
  }
  return patched;
}

core::Result<assets::ComposedTableText> readRulesetTableText(const assets::VirtualFileSystem& vfs,
                                                             const Ruleset& ruleset,
                                                             std::string_view role) {
  const assets::TableKind* kind = kindOf(role);
  if (kind == nullptr) {
    return core::fail(formatMessage(messages::BadPatchRole, role));
  }
  std::optional<assets::AssetId> id;
  if (const assets::AssetId* named = ruleset.table(role)) {
    id = *named;
  } else if (auto parsed = assets::AssetId::parse(kind->defaultId)) {
    id = std::move(*parsed);
  } else {
    return std::unexpected{parsed.error()};
  }
  auto composed = assets::readComposedTableText(vfs, *id, *kind->composition);
  if (!composed) {
    return composed;
  }
  const std::span<const TablePatch> patches = ruleset.tablePatches(role);
  if (patches.empty()) {
    return composed;
  }
  auto table = core::parseYaml(composed->text);
  if (!table) {
    return std::unexpected{table.error()};
  }
  YamlNode patched = std::move(*table);
  for (const TablePatch& patch : patches) {
    auto next = patchTable(patched, patch, *kind->composition);
    if (!next) {
      return std::unexpected{next.error()};
    }
    patched = std::move(*next);
  }
  auto text = core::emitYaml(patched);
  if (!text) {
    return std::unexpected{text.error()};
  }
  composed->text = std::move(*text);
  return composed;
}

core::Result<assets::MoveTable> loadRulesetMoveTable(const assets::VirtualFileSystem& vfs,
                                                     const Ruleset& ruleset) {
  return parsedText<assets::MoveTable>(
      vfs, ruleset, "moves", [](const assets::ComposedTableText& composed) {
        return assets::parseMoveTable(composed.text, composed.engineNumbered);
      });
}

core::Result<assets::ItemTable> loadRulesetItemTable(const assets::VirtualFileSystem& vfs,
                                                     const Ruleset& ruleset) {
  return parsedText<assets::ItemTable>(
      vfs, ruleset, "items", [](const assets::ComposedTableText& composed) {
        return assets::parseItemTable(composed.text, composed.engineNumbered);
      });
}

core::Result<assets::ItemEffectTable>
loadRulesetItemEffectTable(const assets::VirtualFileSystem& vfs, const Ruleset& ruleset) {
  return parsedText<assets::ItemEffectTable>(vfs, ruleset, "item_effects",
                                             [](const assets::ComposedTableText& composed) {
                                               return assets::parseItemEffectTable(composed.text);
                                             });
}

} // namespace dwe::ruleset
