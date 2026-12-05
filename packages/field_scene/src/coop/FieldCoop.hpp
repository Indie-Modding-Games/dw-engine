#pragma once

#include "coop/CoopBodies.hpp"
#include "coop/CoopViews.hpp"

namespace dwe::app {

struct FieldCore;
struct FieldCast;
struct FieldParts;

struct FieldCoop {
  FieldCoop(FieldCore& core, FieldCast& cast, FieldParts& parts);
  CoopBodies coopBodies;
  CoopViews coopViews;
};

} // namespace dwe::app
