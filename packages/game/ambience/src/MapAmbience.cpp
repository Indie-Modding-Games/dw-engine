#include "MapAmbience.hpp"

#include <AssetsMapAmbience.hpp>
#include <AssetsReadById.hpp>
#include <CoreLog.hpp>

#include <algorithm>
#include <expected>
#include <utility>

namespace dwe::game::ambience {

namespace {

// A map id, or a prefix and *.
bool mapMatches(std::string_view pattern, std::string_view mapId) {
  return pattern.ends_with('*') ? mapId.starts_with(pattern.substr(0, pattern.size() - 1))
                                : pattern == mapId;
}

} // namespace

bool openNow(const HeardPlace& place, const AmbienceMoment& moment) {
  const auto shown = [&](std::size_t sprite) { return moment.shown && moment.shown(sprite); };
  return (!place.object || shown(*place.object)) && (!place.unless || !shown(*place.unless));
}

const AmbienceRegion* regionOf(const AmbienceCatalog& catalog, std::string_view mapId) {
  const auto found = std::ranges::find_if(catalog.regions, [&](const AmbienceRegion& region) {
    return std::ranges::any_of(
        region.maps, [&](const std::string& pattern) { return mapMatches(pattern, mapId); });
  });
  return found != catalog.regions.end() ? &*found : nullptr;
}

FieldAmbience fieldAmbience(const AmbienceCatalog& catalog, const MapAmbience* map,
                            std::string_view mapId) {
  FieldAmbience field;
  const AmbienceRegion* region = regionOf(catalog, mapId);
  const std::string_view bedName =
      map != nullptr && map->bed ? std::string_view{*map->bed}
                                 : (region != nullptr ? std::string_view{region->bed} : NoBed);
  if (const AmbienceBed* bed = catalog.bed(bedName)) {
    field.bed = *bed;
    field.animals = bed->animals;
  }
  if (map != nullptr && map->animals) {
    field.animals = *map->animals;
  } else if (region != nullptr && region->animals) {
    field.animals = *region->animals;
  }
  std::erase_if(field.animals,
                [&](const std::string& name) { return catalog.animal(name) == nullptr; });
  if (map == nullptr) {
    return field;
  }
  field.picture = map->picture;
  for (const AmbiencePlace& place : map->places) {
    const AmbienceSound* sound = catalog.sound(place.sound);
    if (sound == nullptr) {
      continue;
    }
    HeardPlace heard{.sound = *sound,
                     .points = place.points,
                     .radius = place.radius,
                     .gain = place.gain,
                     .hours = place.hours.value_or(EveryHour),
                     .object = place.object,
                     .unless = place.unless};
    if (sound->animal.empty()) {
      field.loops.push_back(std::move(heard));
    } else if (const AmbienceAnimal* animal = catalog.animal(sound->animal)) {
      heard.hours = place.hours.value_or(animal->hours);
      field.callers.push_back(std::move(heard));
    }
  }
  return field;
}

FieldAmbience loadFieldAmbience(const AmbienceCatalog& catalog,
                                const assets::VirtualFileSystem& files, std::string_view mapId) {
  const auto id = assets::mapAmbienceId(mapId);
  if (!id || files.resolve(*id) == nullptr) {
    return fieldAmbience(catalog, nullptr, mapId);
  }
  auto text = assets::readDocumentText(files, id->str());
  auto map = text ? assets::parseMapAmbience(*text)
                  : core::Result<MapAmbience>{std::unexpected{text.error()}};
  if (!map) {
    core::logWarning("{}: {}", id->str(), map.error().message);
    return fieldAmbience(catalog, nullptr, mapId);
  }
  for (const std::string& problem : assets::mapProblems(catalog, *map)) {
    core::logWarning("{}: {}", id->str(), problem);
  }
  return fieldAmbience(catalog, &*map, mapId);
}

} // namespace dwe::game::ambience
