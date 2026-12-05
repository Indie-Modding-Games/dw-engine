#pragma once

#include <CoreError.hpp>
#include <FieldItems.hpp>
#include <Ruleset.hpp>

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::session {

// The ruleset section of the items on the ground and the chests.
inline constexpr std::string_view FieldItemsSection = "field_items";

// A sound of the original's: the sound `sound` of slot `slot` (sound.c: playSound).
struct SoundCue {
  std::int64_t slot = 0;
  std::int64_t sound = 0;
};

// The clips of the feeding scene, by the original's animation ids (startAnimation).
struct FeedClips {
  std::uint32_t playerOffer = 0;
  std::uint32_t playerRefused = 0;
  std::uint32_t partnerIdle = 0;
  std::uint32_t partnerEat = 0;
  std::uint32_t partnerRefuse = 0;
  // A hungry partner's joy after its favourite food or a meal that fed it (partnerHandleFoodFeed).
  std::uint32_t partnerCheer = 0;
};

// Giving the partner an item in the field (partner.c: partnerTickFeedItem, checkEatDistance,
// ITEM_TAKE_DISTANCE).
struct FeedRules {
  SoundCue sound;
  // The partner takes the item at rangeBase + rangePerDistance * its take distance or nearer.
  std::int32_t rangeBase = 0;
  std::int32_t rangePerDistance = 0;
  // The take distance of a species, by species id; defaultDistance for the others.
  std::int32_t defaultDistance = 0;
  std::map<std::string, std::int32_t, std::less<>> distances;
  // The player's offer clip frame past which the partner takes or refuses it, and the partner's
  // eat clip frame on which the player lowers the hand.
  std::int32_t offerFrame = 0;
  std::int32_t handDownFrame = 0;
  FeedClips clips;

  // The range for a species (checkEatDistance's targetDistance).
  [[nodiscard]] float rangeOf(std::string_view species) const;
};

// The partner's walk to the toilet (partner.c: tickPartnerToilet): the camera's move to the toilet
// and back, in the original's frames, and the clip at the toilet.
struct ToiletWalkRules {
  std::int32_t cameraFrames = 0;
  std::uint32_t partnerClip = 0;
};

// Praising and scolding the partner in the field (partner.c: partnerTickPraiseScold; tamer.c:
// tamerTickPraiseScold): the clips, by the original's animation ids, the player's gesture and the
// partner's answer to it.
struct PraiseScoldRules {
  std::uint32_t praisePlayerClip = 0;
  // The player's praise clip for a tall partner: one of level tallFromLevel (by the original's
  // level numbers) or higher that is not one of shortSpecies.
  std::uint32_t praiseTallPlayerClip = 0;
  std::uint32_t praisePartnerClip = 0;
  std::uint32_t scoldPlayerClip = 0;
  std::uint32_t scoldPartnerClip = 0;
  // The partner's clip for a scold right after a refusal or a pile on the ground.
  std::uint32_t boostedScoldPartnerClip = 0;
  std::int32_t tallFromLevel = 0;
  std::vector<std::string> shortSpecies;

  // The player's praise clip for a partner of this level (by the original's numbers) and species.
  [[nodiscard]] std::uint32_t praisePlayerClipFor(std::int32_t level,
                                                  std::string_view species) const;
};

// The field_items section: the ground items and the chests, and the field's sounds.
struct FieldItemsRules {
  game::field::FieldItemRules items;
  SoundCue pickupSound;
  // The player's clip while an item on the ground is offered, by the original's animation id
  // (tamer.c: tamerTickPickupItem); without one the player stands as it was.
  std::optional<std::uint32_t> pickupPlayerClip;
  SoundCue toiletSound;
  SoundCue sleepSound;
  SoundCue praiseSound;
  SoundCue scoldSound;
  // Without one, an item from the bag goes to the partner at once.
  std::optional<FeedRules> feed;
  // Without one, the partner goes at the toilet where it stands.
  std::optional<ToiletWalkRules> toiletWalk;
  // Without one, praise and scold apply once the partner is beside the player, with no clips.
  std::optional<PraiseScoldRules> praiseScold;
};

// Reads the field_items section; errors name the file and line.
core::Result<FieldItemsRules> readFieldItemRules(const ruleset::Section& section);

} // namespace dwe::session
