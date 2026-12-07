#include <AssetsSpeciesSounds.hpp>

#include <algorithm>

namespace dwe::assets {

const SpeciesSoundEvent* findSpeciesSoundEvent(std::string_view key) {
  const auto found = std::ranges::find(SpeciesSoundEvents, key, &SpeciesSoundEvent::key);
  return found != SpeciesSoundEvents.end() ? &*found : nullptr;
}

const SpeciesSoundEvent* speciesSoundEventAt(std::int64_t slot, std::int64_t value) {
  const auto found = std::ranges::find_if(SpeciesSoundEvents, [&](const SpeciesSoundEvent& event) {
    return event.slot == slot && event.value == value;
  });
  return found != SpeciesSoundEvents.end() ? &*found : nullptr;
}

} // namespace dwe::assets
