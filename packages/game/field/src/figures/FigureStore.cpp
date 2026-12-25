#include <FigureStore.hpp>

namespace dwe::game::field {

void FigureStore::put(std::string_view map, std::int32_t figure, glm::ivec2 point) {
  maps_[std::string{map}].insert_or_assign(figure, point);
}

void FigureStore::forget(std::string_view map, std::int32_t figure) {
  const auto places = maps_.find(map);
  if (places == maps_.end()) {
    return;
  }
  places->second.erase(figure);
  if (places->second.empty()) {
    maps_.erase(places);
  }
}

void FigureStore::forget(std::string_view map) {
  if (const auto places = maps_.find(map); places != maps_.end()) {
    maps_.erase(places);
  }
}

const FigureStore::Places& FigureStore::of(std::string_view map) const {
  static const Places None;
  const auto places = maps_.find(map);
  return places != maps_.end() ? places->second : None;
}

} // namespace dwe::game::field
