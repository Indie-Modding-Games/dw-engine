#include <Field.hpp>
#include <FigureRiders.hpp>
#include <Figures.hpp>

#include <algorithm>
#include <utility>

namespace dwe::game::field {

void FigureRiders::set(std::vector<FigureRider> riders) {
  riders_ = std::move(riders);
  std::erase_if(riders_, [this](const FigureRider& rider) {
    const FigureOnMap* figure = field_->stage().figures().find(rider.figure);
    return figure == nullptr || !figure->figure.ride;
  });
  carry();
}

void FigureRiders::carry() {
  entt::registry& registry = field_->bodies().world->registry();
  for (const FigureRider& rider : riders_) {
    if (!rider.entity || !registry.valid(*rider.entity)) {
      continue;
    }
    const FigureOnMap& figure = *field_->stage().figures().find(rider.figure);
    const scene::Pose seat = figure.seatAt(figure.raised());
    auto& transform = registry.get<scene::Transform>(*rider.entity);
    // Drawn between the same two places as the figure.
    transform.previousPosition = figure.seatAt(figure.drawnLast).position;
    transform.previousYaw = seat.yaw;
    transform.position = seat.position;
    transform.yaw = seat.yaw;
  }
}

bool FigureRiders::taken(std::int32_t figure) const {
  return std::ranges::contains(riders_, figure, &FigureRider::figure);
}

std::optional<std::int32_t> FigureRiders::figureUnder(PlayerId id) const {
  const auto rider = std::ranges::find(riders_, id, &FigureRider::id);
  return rider != riders_.end() ? std::optional{rider->figure} : std::nullopt;
}

} // namespace dwe::game::field
