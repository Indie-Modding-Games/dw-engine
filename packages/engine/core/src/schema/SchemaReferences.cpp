#include "schema/SchemaReferences.hpp"

#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace dwe::core {

namespace {

// The schemas a node applies to the same value: its $ref, anyOf, oneOf and not.
std::vector<std::size_t> inPlace(const SchemaNode& node) {
  std::vector<std::size_t> applied{node.applied.anyOf};
  applied.insert(applied.end(), node.applied.oneOf.begin(), node.applied.oneOf.end());
  for (const std::optional<std::size_t> one : {node.applied.ref, node.applied.negated}) {
    if (one) {
      applied.push_back(*one);
    }
  }
  return applied;
}

enum class Visit : std::uint8_t { New, Open, Done };

// Depth first without recursion from one node: a node and the next of its in-place schemas to
// follow. False when a schema leads back to one still open.
bool followFrom(std::size_t start, std::span<const SchemaNode> nodes, std::vector<Visit>& visits) {
  std::vector<std::pair<std::size_t, std::size_t>> path;
  visits[start] = Visit::Open;
  path.emplace_back(start, 0);
  while (!path.empty()) {
    auto& [at, next] = path.back();
    const std::vector<std::size_t> applied = inPlace(nodes[at]);
    if (next == applied.size()) {
      visits[at] = Visit::Done;
      path.pop_back();
      continue;
    }
    const std::size_t to = applied[next++];
    if (visits[to] == Visit::Open) {
      return false;
    }
    if (visits[to] == Visit::New) {
      visits[to] = Visit::Open;
      path.emplace_back(to, 0);
    }
  }
  return true;
}

} // namespace

Result<void> checkReferenceCycles(std::span<const SchemaNode> nodes) {
  std::vector<Visit> visits(nodes.size(), Visit::New);
  for (std::size_t start = 0; start < nodes.size(); ++start) {
    if (visits[start] == Visit::New && !followFrom(start, nodes, visits)) {
      return fail("the schema has a cycle of $ref");
    }
  }
  return {};
}

} // namespace dwe::core
