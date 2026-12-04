#pragma once

#include "field/actors/ActorAnimation.hpp"
#include "field/actors/ActorFlames.hpp"
#include "field/actors/ActorPoses.hpp"
#include "field/actors/ClipSounds.hpp"
#include "field/actors/MapNpcActors.hpp"
#include "field/actors/PartnerFollowLook.hpp"
#include "field/actors/PartnerSceneClip.hpp"
#include "field/actors/PlayerSceneClip.hpp"
#include "field/actors/SpeciesModels.hpp"
#include "field/actors/SpriteStandIns.hpp"

namespace dwe::app {

struct FieldCore;
struct FieldCast;
struct FieldParts;

struct FieldActors {
  FieldActors(FieldCore& core, FieldCast& cast, FieldParts& parts);
  SpeciesModelsState speciesModelsState;
  ActorPosesState actorPosesState;
  PartnerFollowLookState partnerFollowLookState;
  PartnerSceneClipState partnerSceneClipState;
  SpeciesModels speciesModels;
  ActorPoses actorPoses;
  ActorAnimation actorAnimation;
  ClipSounds clipSounds;
  PartnerFollowLook partnerFollowLook;
  PartnerSceneClip partnerSceneClip;
  PlayerSceneClip playerSceneClip;
  MapNpcActors mapNpcActors;
  SpriteStandIns spriteStandIns;
  ActorFlames actorFlames;
};

} // namespace dwe::app
