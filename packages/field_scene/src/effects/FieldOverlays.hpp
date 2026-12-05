#pragma once

#include "effects/FieldFx.hpp"
#include "effects/SceneImages.hpp"
#include "sprites/ItemSprites.hpp"
#include "sprites/StoryOverlay.hpp"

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
