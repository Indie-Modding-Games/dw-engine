#pragma once

#include "camera/FieldCamera.hpp"
#include "scene/FieldDrawers.hpp"

namespace dwe::app {

struct FieldCore;
struct FieldCast;
struct FieldParts;

struct FieldView {
  FieldView(FieldCore& core, FieldCast& cast, FieldParts& parts);
  FieldCameraState cameraState;
  FieldCamera camera;
  FieldDrawers drawers;
};

} // namespace dwe::app
