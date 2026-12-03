#include <DynamicRegistry.hpp>
#include <dwe/core/message.hpp>

#include <algorithm>
#include <utility>

namespace dwe::modules {
namespace {

constexpr std::string_view AlreadyRegistered = "{} adds {} {}, which {} added already";

} // namespace

core::Result<void> DynamicRegistry::add(DynamicEntry entry) {
  if (const DynamicEntry* taken = find(entry.kind, entry.id)) {
    return core::fail(
        core::formatMessage(AlreadyRegistered, entry.owner, entry.kind, entry.id, taken->owner));
  }
  entries_.push_back(std::move(entry));
  return {};
}

void DynamicRegistry::removeOwner(std::string_view owner) {
  std::erase_if(entries_, [owner](const DynamicEntry& entry) { return entry.owner == owner; });
}

const DynamicEntry* DynamicRegistry::find(std::string_view kind, std::string_view id) const {
  const auto found = std::ranges::find_if(
      entries_, [&](const DynamicEntry& entry) { return entry.kind == kind && entry.id == id; });
  return found == entries_.end() ? nullptr : &*found;
}

std::vector<const DynamicEntry*> DynamicRegistry::entriesOf(std::string_view kind) const {
  std::vector<const DynamicEntry*> found;
  for (const DynamicEntry& entry : entries_) {
    if (entry.kind == kind) {
      found.push_back(&entry);
    }
  }
  return found;
}

} // namespace dwe::modules
