#pragma once

#include <memory>
#include <optional>

#include "WalkAsRookie.hpp"
#include "curling/cup/CurlingCupRunner.hpp"
#include "curling/match/CurlingScreen.hpp"
#include "field_care.hpp"
#include "field_numbers.hpp"
#include "fishing/fishing/FishingScreen.hpp"
#include "inventory/field_items/FieldItemsScreen.hpp"
#include "partner/field/PraiseScoldCall.hpp"
#include "tournament/medals/AwardScreen.hpp"

namespace dwe::app {

struct PlayCore;

// What the player does on the field itself: the items on the ground, the care, the damage numbers,
// the medals, the praise and scold call, the fishing and the stones game.
struct PlayField {
  explicit PlayField(PlayCore& core);

  FieldItemsScreen fieldItemsScreen;
  // The poop cleanup on the field; none without the session's poop care.
  std::unique_ptr<FieldCare> fieldCare;
  // The numbers over the partner the story's deal_damage shows on the field.
  std::optional<FieldNumbers> fieldNumbers;
  AwardScreen awardScreen;
  PraiseScoldCall praiseScold;
  FishingScreen fishingScreen;
  CurlingScreen curlingScreen;
  CurlingCupRunner curlingCup;
  WalkAsRookie walkAsRookie;
};

} // namespace dwe::app
