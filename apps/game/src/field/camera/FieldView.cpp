#include "field/camera/FieldView.hpp"

#include "field/scene/FieldParts.hpp"

namespace dwe::app {

FieldView::FieldView(FieldCore& core, FieldCast& /*cast*/, FieldParts& parts)
    : camera{core, parts.view.cameraState}, drawers{core} {}

} // namespace dwe::app
