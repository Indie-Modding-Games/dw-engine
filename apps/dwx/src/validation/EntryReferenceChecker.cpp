#include "validation/EntryReferenceChecker.hpp"

#include <AssetId.hpp>
#include <CoreMessage.hpp>
#include <CoreYaml.hpp>
#include <TableComposition.hpp>

#include <algorithm>

#include "messages.hpp"

namespace dwe::dwx::validation {

namespace {

using core::YamlNode;

// The composed table as a YAML mapping, or nothing when it cannot be read.
std::optional<YamlNode> composedTable(const assets::VirtualFileSystem& stack,
                                      const assets::TableKind& kind) {
  const auto id = assets::AssetId::parse(kind.defaultId);
  if (!id || stack.resolve(*id) == nullptr) {
    return std::nullopt;
  }
  const auto text = assets::readComposedTable(stack, *id, *kind.composition);
  auto table =
      text ? core::parseYaml(*text) : core::Result<YamlNode>{std::unexpected{text.error()}};
  if (!table || !table->isMapping()) {
    return std::nullopt;
  }
  return std::move(*table);
}

void collectSectionIds(const YamlNode& table, const assets::EntrySection& section,
                       std::set<std::string, std::less<>>& ids) {
  const YamlNode* entries = section.ownsIds ? table.find(section.section) : nullptr;
  if (entries == nullptr || !entries->isSequence()) {
    return;
  }
  for (const YamlNode& entry : entries->items()) {
    const YamlNode* key = entry.isMapping() ? entry.find(section.entryKey) : nullptr;
    if (key != nullptr && key->isScalar()) {
      ids.insert(key->text());
    }
  }
}

} // namespace

void EntryReferenceChecker::check(const std::string& file,
                                  const core::SchemaAnnotation& annotation) {
  log_->countReference();
  const auto kind = std::ranges::find(assets::composedTableKinds(), annotation.annotation,
                                      &assets::TableKind::defaultId);
  if (kind == assets::composedTableKinds().end()) {
    log_->add(
        file, annotation.line, annotation.column,
        core::formatMessage(messages::EntryReferenceTable, annotation.path, annotation.annotation));
    return;
  }
  const EntryIds* ids = entryIds(*kind);
  if (ids != nullptr && !ids->contains(annotation.value)) {
    log_->add(file, annotation.line, annotation.column,
              core::formatMessage(messages::EntryReferenceUnknown, annotation.path,
                                  annotation.value, annotation.annotation));
  }
}

const EntryReferenceChecker::EntryIds*
EntryReferenceChecker::entryIds(const assets::TableKind& kind) {
  auto found = entryIds_.find(kind.defaultId);
  if (found == entryIds_.end()) {
    found = entryIds_.emplace(std::string{kind.defaultId}, readEntryIds(kind)).first;
  }
  return found->second ? &*found->second : nullptr;
}

std::optional<EntryReferenceChecker::EntryIds>
EntryReferenceChecker::readEntryIds(const assets::TableKind& kind) const {
  const auto table = composedTable(*stack_, kind);
  if (!table) {
    return std::nullopt;
  }
  EntryIds ids;
  for (const assets::EntrySection& section : kind.composition->sections) {
    collectSectionIds(*table, section, ids);
  }
  return ids;
}

} // namespace dwe::dwx::validation
