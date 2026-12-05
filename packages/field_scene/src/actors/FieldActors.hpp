#pragma once

#include "actors/ActorAnimation.hpp"
#include "actors/ActorFlames.hpp"
#include "actors/ActorPoses.hpp"
#include "actors/ClipSounds.hpp"
#include "actors/MapNpcActors.hpp"
#include "actors/PartnerFollowLook.hpp"
#include "actors/PartnerSceneClip.hpp"
#include "actors/PlayerSceneClip.hpp"
#include "actors/SpeciesModels.hpp"
#include "actors/SpriteStandIns.hpp"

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
