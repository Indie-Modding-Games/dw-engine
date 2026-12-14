#pragma once

#include <CoreError.hpp>
#include <CoreYaml.hpp>
#include <ItemEffectTable.hpp>
#include <ItemTable.hpp>
#include <MoveTable.hpp>
#include <Ruleset.hpp>
#include <TableComposition.hpp>
#include <VirtualFileSystem.hpp>

#include <array>
#include <string_view>

// A ruleset's patches (apps/docs/architecture/rulesets.md, "Patches"): a section changed key by key
// on top of the one its chain gives, and a table's entries changed field by field.
namespace dwe::ruleset {

// The folders of a ruleset that hold its patches: rules/<id>/section_patches/<section>.yaml and
// rules/<id>/table_patches/<role>.yaml.
inline constexpr std::string_view SectionPatchesFolder = "section_patches";
inline constexpr std::string_view TablePatchesFolder = "table_patches";

// The table roles a ruleset may patch: those whose readers take the ruleset's patches.
inline constexpr std::array<std::string_view, 5> PatchableTableRoles{"digimon", "raise", "moves",
                                                                     "items", "item_effects"};

// `patch` over `base`: a mapping keeps base's keys in place with patched values and adds the new
// ones at the end; a sequence of mappings that all carry the same key (id, map or item, unique in
// base) changes its items by that key and adds the new ones at the end; anything else is replaced.
[[nodiscard]] core::YamlNode mergeYaml(const core::YamlNode& base, const core::YamlNode& patch);

// A composed table with a patch applied: each section of the patch names an entry section of the
// table, and each of its rows an entry by its key, whose fields mergeYaml changes. A row of an
// entry the table does not have, or one that changes the key or the index, is an error.
core::Result<core::YamlNode> patchTable(const core::YamlNode& table, const TablePatch& patch,
                                        const assets::TableComposition& composition);

// The YAML text of a table role of the ruleset (the table it names, or the role's default one),
// composed from the packs and with the ruleset chain's patches applied, farthest first.
core::Result<assets::ComposedTableText> readRulesetTableText(const assets::VirtualFileSystem& vfs,
                                                             const Ruleset& ruleset,
                                                             std::string_view role);

// The ruleset's tables of moves, items and item effects, with its patches.
core::Result<assets::MoveTable> loadRulesetMoveTable(const assets::VirtualFileSystem& vfs,
                                                     const Ruleset& ruleset);
core::Result<assets::ItemTable> loadRulesetItemTable(const assets::VirtualFileSystem& vfs,
                                                     const Ruleset& ruleset);
core::Result<assets::ItemEffectTable>
loadRulesetItemEffectTable(const assets::VirtualFileSystem& vfs, const Ruleset& ruleset);

} // namespace dwe::ruleset
