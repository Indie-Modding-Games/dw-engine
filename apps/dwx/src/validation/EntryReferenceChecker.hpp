#pragma once

#include <AssetsTableKinds.hpp>
#include <JsonSchema.hpp>
#include <VirtualFileSystem.hpp>

#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>

#include "validation/ValidationLog.hpp"

namespace dwe::dwx::validation {

// The ids that must be entries of a content table (EntryReferenceKeyword).
class EntryReferenceChecker {
public:
  EntryReferenceChecker(const assets::VirtualFileSystem& stack, ValidationLog& log)
      : stack_(&stack), log_(&log) {}

  void check(const std::string& file, const core::SchemaAnnotation& annotation);

private:
  // The ids of a content table's entries.
  using EntryIds = std::set<std::string, std::less<>>;

  // The ids of a content table's entries as the packs compose it, read the first time they are
  // asked for; nullptr when the table cannot be read, which checkContent reports.
  const EntryIds* entryIds(const assets::TableKind& kind);
  [[nodiscard]] std::optional<EntryIds> readEntryIds(const assets::TableKind& kind) const;

  const assets::VirtualFileSystem* stack_;
  ValidationLog* log_;
  std::map<std::string, std::optional<EntryIds>, std::less<>> entryIds_;
};

} // namespace dwe::dwx::validation
