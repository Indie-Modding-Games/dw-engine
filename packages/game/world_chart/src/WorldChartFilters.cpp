#include <WorldChartFilters.hpp>
#include <WorldChartPoints.hpp>

#include <algorithm>

namespace dwe::game::world_chart {

std::vector<Service> knownServices(const WorldChart& chart, const Known& known,
                                   std::string_view id) {
  if (const Place* place = chart.place(id)) {
    return known.places.contains(id) ? place->services : std::vector<Service>{};
  }
  return servicesIn(chart, known, id);
}

bool Filters::passes(const WorldChart& chart, const Known& known, std::string_view id) const {
  if (!any() || chart.land(id) != nullptr) {
    return true;
  }
  if (visited && (known.places.contains(id) || known.zones.contains(id))) {
    return true;
  }
  return !found(chart, known, id).empty();
}

std::vector<Service> Filters::found(const WorldChart& chart, const Known& known,
                                    std::string_view id) const {
  std::vector<Service> there = knownServices(chart, known, id);
  std::erase_if(there, [this](Service service) { return !services.contains(service); });
  return there;
}

void Filters::toggle(Service service) {
  if (services.erase(service) == 0) {
    services.insert(service);
  }
}

std::size_t placesWith(const WorldChart& chart, const Known& known, Service service) {
  return static_cast<std::size_t>(std::ranges::count_if(chart.places, [&](const Place& place) {
    return known.places.contains(place.id) && std::ranges::contains(place.services, service);
  }));
}

} // namespace dwe::game::world_chart
