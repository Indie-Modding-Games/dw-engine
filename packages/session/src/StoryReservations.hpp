#pragma once

#include <CoreError.hpp>

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::assets {
class VirtualFileSystem;
} // namespace dwe::assets

// The story state each pack claims for itself (`story/reserved.yaml` in the pack,
// apps/docs/modding/story.md#reserved-story-state): ranges of triggers, variables and wide
// registers. Two mounted packs that claim the same number get a warning in the log.
namespace dwe::session {

inline constexpr std::string_view StoryReservedId = "story/reserved";

enum class StoryClaimKind { Trigger, Variable, WideRegister };

struct StoryClaim {
  std::string pack;
  StoryClaimKind kind = StoryClaimKind::Trigger;
  // Both ends included.
  std::int32_t first = 0;
  std::int32_t last = 0;
};

// Each mounted pack's claims, bottom of the stack first; a file that cannot be read is an error
// that names its pack.
core::Result<std::vector<StoryClaim>> readStoryClaims(const assets::VirtualFileSystem& files);
core::Result<std::vector<StoryClaim>> parseStoryClaims(std::string_view pack,
                                                       std::string_view yaml);

// One message per pair of claims of different packs that share numbers.
[[nodiscard]] std::vector<std::string> storyClaimOverlaps(const std::vector<StoryClaim>& claims);

// Reads the claims and logs the overlaps; a file that cannot be read is logged too.
void warnStoryClaimOverlaps(const assets::VirtualFileSystem& files);

} // namespace dwe::session
