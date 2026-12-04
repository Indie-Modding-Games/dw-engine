#pragma once

#include "field/effects/FieldFx.hpp"
#include "field/effects/SceneImages.hpp"
#include "field/sprites/ItemSprites.hpp"
#include "field/sprites/StoryOverlay.hpp"

namespace dwe::app {

struct FieldCore;
struct FieldCast;
struct FieldParts;

struct FieldOverlays {
  FieldOverlays(FieldCore& core, FieldCast& cast, FieldParts& parts);
  FieldFxState fxState;
  ItemSpritesState itemSpritesState;
  StoryOverlayState storyOverlayState;
  FieldFx fx;
  SceneImages sceneImages;
  ItemSprites itemSprites;
  StoryOverlay storyOverlay;
};

} // namespace dwe::app
