#include <CoreLog.hpp>
#include <ExitGate.hpp>
#include <Field.hpp>

namespace dwe::game::field {

bool ExitGate::open(const MapChange& change) {
  const std::string& map = field_->terrain().mapId();
  if (held_) {
    core::logDebug("[field] exits held: {} cell {} to {} stays closed", map, change.trigger,
                   change.map);
    closedNow_ = true;
    return false;
  }
  if (!filter_ || filter_(map, change.map)) {
    return true;
  }
  core::logDebug("[port:field] exit filter: {} cell {} to {} exit {} stays closed", map,
                 change.trigger, change.map, change.exit);
  closed_ = change;
  closedNow_ = true;
  return false;
}

bool ExitGate::lets(std::string_view target) const {
  return !filter_ || filter_(field_->terrain().mapId(), target);
}

} // namespace dwe::game::field
