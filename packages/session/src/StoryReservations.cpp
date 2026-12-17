#include <AssetId.hpp>
#include <CoreLog.hpp>
#include <StoryReservations.hpp>
#include <VirtualFileSystem.hpp>
#include <YamlReader.hpp>

#include <game_table_document.hpp>

#include <algorithm>
#include <array>
#include <format>
#include <utility>

namespace dwe::session {

namespace {

using assets::YamlReader;
using core::YamlNode;

struct ClaimKey {
  std::string_view key;
  StoryClaimKind kind;
};

constexpr std::array ClaimKeys{ClaimKey{"triggers", StoryClaimKind::Trigger},
                               ClaimKey{"variables", StoryClaimKind::Variable},
                               ClaimKey{"wide_registers", StoryClaimKind::WideRegister}};

std::string_view claimKindName(StoryClaimKind kind) {
  switch (kind) {
  case StoryClaimKind::Trigger:
    return "triggers";
  case StoryClaimKind::Variable:
    return "variables";
  case StoryClaimKind::WideRegister:
    return "wide registers";
  }
  return "triggers";
}

void readClaim(YamlReader& reader, const YamlNode& item, StoryClaim& claim) {
  if (item.isSequence()) {
    const auto ends = reader.sequence(item, "a range", 2);
    if (ends.size() == 2) {
      claim.first = reader.integer<std::int32_t>(ends[0]);
      claim.last = reader.integer<std::int32_t>(ends[1]);
    }
  } else {
    claim.first = claim.last = reader.integer<std::int32_t>(item);
  }
  if (reader.ok() && (claim.first < 0 || claim.last < claim.first)) {
    reader.fail(item, "a range runs from a number to one not below it, from 0");
  }
}

} // namespace

core::Result<std::vector<StoryClaim>> parseStoryClaims(std::string_view pack,
                                                       std::string_view yaml) {
  const std::string what = std::format("{}:{}", pack, StoryReservedId);
  auto tree = assets::parseTableDocument(yaml, what);
  if (!tree) {
    return std::unexpected{tree.error()};
  }
  YamlReader reader;
  std::vector<StoryClaim> claims;
  if (reader.expectKeys(*tree, what, {}, {"triggers", "variables", "wide_registers"})) {
    for (const ClaimKey& key : ClaimKeys) {
      const YamlNode* list = tree->find(key.key);
      if (list == nullptr) {
        continue;
      }
      for (const YamlNode& item : reader.sequence(*list, key.key)) {
        StoryClaim& claim =
            claims.emplace_back(StoryClaim{.pack = std::string{pack}, .kind = key.kind});
        readClaim(reader, item, claim);
      }
    }
  }
  return reader.finish(std::move(claims), what);
}

core::Result<std::vector<StoryClaim>> readStoryClaims(const assets::VirtualFileSystem& files) {
  auto id = assets::AssetId::parse(StoryReservedId);
  if (!id) {
    return std::unexpected{id.error()};
  }
  std::vector<StoryClaim> claims;
  for (const assets::AssetSource& source : files.sources(*id)) {
    const std::string& pack = files.packOf(source).manifest.id;
    auto bytes = files.read(source);
    if (!bytes) {
      return std::unexpected{bytes.error()};
    }
    auto read = parseStoryClaims(
        pack, std::string_view{reinterpret_cast<const char*>(bytes->data()), bytes->size()});
    if (!read) {
      return std::unexpected{read.error()};
    }
    std::ranges::move(*read, std::back_inserter(claims));
  }
  return claims;
}

std::vector<std::string> storyClaimOverlaps(const std::vector<StoryClaim>& claims) {
  std::vector<std::string> overlaps;
  for (std::size_t one = 0; one < claims.size(); ++one) {
    for (std::size_t other = one + 1; other < claims.size(); ++other) {
      const StoryClaim& a = claims[one];
      const StoryClaim& b = claims[other];
      if (a.pack == b.pack || a.kind != b.kind || a.last < b.first || b.last < a.first) {
        continue;
      }
      overlaps.push_back(std::format(
          "story: packs '{}' and '{}' both claim {} {}-{}; their stories may change each other's "
          "state",
          a.pack, b.pack, claimKindName(a.kind), std::max(a.first, b.first),
          std::min(a.last, b.last)));
    }
  }
  return overlaps;
}

void warnStoryClaimOverlaps(const assets::VirtualFileSystem& files) {
  auto claims = readStoryClaims(files);
  if (!claims) {
    core::logWarning("story: the packs' reserved story state cannot be read: {}",
                     claims.error().message);
    return;
  }
  for (const std::string& overlap : storyClaimOverlaps(*claims)) {
    core::logWarning("{}", overlap);
  }
}

} // namespace dwe::session
