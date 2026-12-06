#pragma once

#include <functional>
#include <utility>

namespace dwe::routing {

// A route's condition: a const member of the controller that says whether the route may run now
// (talking, StoryAllows, NotInMenu...). What it asks comes through the controller's dependencies,
// so the rule stays with the feature that owns it.
template <auto Predicate>
struct WhenPart {
  template <class Controller>
  [[nodiscard]] static bool allows(const Controller& controller) {
    return std::invoke(Predicate, controller);
  }
};

template <auto Predicate>
inline constexpr WhenPart<Predicate> when{};

} // namespace dwe::routing
