#include "field/scene/FieldParts.hpp"

namespace dwe::app {

FieldParts::FieldParts(FieldCore& core, FieldCast& cast)
    : actors{core, cast, *this}, coop{core, cast, *this}, battle{core, cast, *this},
      techniques{core, cast, *this}, look{core, cast, *this}, overlays{core, cast, *this},
      maps{core, cast, *this}, view{core, cast, *this}, queries{core}, actorsPort{actors},
      warps{core, maps.mapEntry} {}

} // namespace dwe::app
