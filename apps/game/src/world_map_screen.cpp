#include "world_map_screen.hpp"

#include <ContentId.hpp>
#include <CoreLog.hpp>
#include <FieldFeature.hpp>
#include <LocalizationCatalog.hpp>

#include <algorithm>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace dwe::app {
namespace {

constexpr std::string_view WorldMapRevision = "world_map.revision";
constexpr std::string_view RegionList = "world_map.region";
constexpr std::string_view ExitList = "world_map.exit";
constexpr std::string_view PlayerList = "world_map.player";
constexpr std::string_view ImageName = "world_map";
constexpr std::string_view ImageSetting = "world_map.image";

// In percent of the map's frame, which the document positions the labels and the marker in.
double percent(float unit) {
  constexpr double Hundred = 100.0;
  return static_cast<double>(unit) * Hundred;
}

// The name of the map the player is on: a pack's map has a name of its own (mapNameKeyOf), an
// original one the place name of its entry.
std::string hereKey(const FieldFeature& scene, std::optional<std::int32_t> herePlace) {
  const auto id = assets::ContentId::parse(scene.field().terrain().mapId());
  if (id && id->isNamespaced()) {
    return scene.queries().nameKeyOf(scene.field().terrain().mapId());
  }
  return herePlace ? localization::mapNameKey(*herePlace) : std::string{};
}

// Where the exits of the player's map lead, its scripts' map changes included.
std::vector<std::string> doorsOf(const FieldFeature& scene) {
  return exitMapsOf(scene.queries().map(), scene.field().terrain().mapId(),
                    scene.field().triggers().warps().all());
}

} // namespace

WorldMapScreen::WorldMapScreen(WorldMapScreenDesc desc)
    : desc_(desc), stage_{*desc.ui, *desc.files} {}

bool WorldMapScreen::load() {
  if (loadTried_) {
    return layout_.has_value();
  }
  loadTried_ = true;
  const auto id = assets::AssetId::parse(WorldMapLayoutAsset);
  auto bytes = id ? desc_.files->read(*id) : core::Result<std::vector<std::byte>>{};
  if (!id || !bytes) {
    core::logWarning("world map: {} cannot be read; the M key opens nothing", WorldMapLayoutAsset);
    return false;
  }
  const std::string_view text{reinterpret_cast<const char*>(bytes->data()), bytes->size()};
  auto layout = parseWorldMapLayout(text);
  if (!layout) {
    core::logWarning("world map: {}", layout.error().message);
    return false;
  }
  layout_ = std::move(*layout);
  return true;
}

bool WorldMapScreen::open(const FieldFeature& scene, WorldMapArrival arrival) {
  const assets::MapTable* maps = scene.queries().mapTable();
  if (maps == nullptr || !load()) {
    return false;
  }
  const std::string& mapId = scene.field().terrain().mapId();
  const std::optional<std::size_t> here = layout_->regionOfMap(*maps, mapId);
  painting_.ask(*layout_, knownRegions(*layout_, *maps, arrival.visited, here));
  const std::vector<std::string> doors = doorsOf(scene);
  arrival.mapId = mapId;
  arrival.doors = doors;
  stage_.open(std::move(arrival));
  ++opened_;
  screens::publish(*desc_.ui, settings(scene), WorldMapRevision);
  desc_.ui->show(WorldMapDocument, true);
  open_ = true;
  core::logDebug("world map: opened on {} (area {})", mapId,
                 here ? layout_->regions[*here].id : std::string{"none"});
  return true;
}

void WorldMapScreen::setPlayers(const FieldFeature& scene, std::vector<WorldMapPlayer> players) {
  if (players == stage_.friends().players()) {
    return;
  }
  stage_.setFriends(std::move(players));
  if (open_ && scene.queries().mapTable() != nullptr) {
    screens::publish(*desc_.ui, settings(scene), WorldMapRevision);
  }
}

void WorldMapScreen::close() {
  if (open_) {
    stage_.close();
    desc_.ui->hide(WorldMapDocument);
    open_ = false;
  }
}

void WorldMapScreen::update(const WorldMapMoment& moment) {
  stage_.update(moment);
  if (auto image = painting_.poll()) {
    image_ = desc_.ui->setGeneratedImage(ImageName, std::move(*image));
    screens::publish(*desc_.ui, {{.name = std::string{ImageSetting}, .value = image_}},
                     WorldMapRevision);
  }
}

// A player outside the painted areas goes off the picture.
void WorldMapScreen::addPlayers(screens::ScreenSettings& out, const assets::MapTable& maps,
                                std::optional<std::size_t> here) const {
  const std::vector<WorldMapPlayer>& players = stage_.friends().players();
  const std::vector<WorldMapPlayerMark> marks = worldMapPlayerMarks(*layout_, maps, players, here);
  out.push_back({.name = "world_map.players", .value = static_cast<double>(players.size())});
  for (std::size_t i = 0; i < players.size(); ++i) {
    const WorldMapPlayer& player = players[i];
    const auto mark = std::ranges::find(marks, i, &WorldMapPlayerMark::player);
    const ui::WorldMapPoint at = mark != marks.end() ? mark->at : ui::WorldMapPoint{-1.0F, -1.0F};
    const auto add = [&](std::string_view field, ui::UiValue value) {
      out.push_back(
          {.name = screens::listEntryName(PlayerList, i, field), .value = std::move(value)});
    };
    add("name", player.label.name);
    add("name_key", player.label.key);
    add("number", static_cast<double>(player.label.number));
    add("x", percent(at.u));
    add("y", percent(at.v));
    add("fighting", player.fighting);
    add("id", static_cast<double>(player.id));
    add("go", player.canGo);
    add("partner", player.partner);
  }
}

screens::ScreenSettings WorldMapScreen::settings(const FieldFeature& scene) const {
  const WorldMapLayout& layout = *layout_;
  const assets::MapTable& maps = *scene.queries().mapTable();
  const std::string& mapId = scene.field().terrain().mapId();
  const assets::MapEntry* entry = maps.find(mapId);
  const std::optional<std::int32_t> herePlace =
      entry != nullptr ? std::optional{entry->loadingName} : std::nullopt;
  const std::optional<std::size_t> here = layout.regionOfMap(maps, mapId);
  const std::vector<WorldMapExit> exits = worldMapExits(layout, maps, doorsOf(scene), herePlace);
  const std::optional<ui::WorldMapPoint> marker = worldMapMarker(layout, here);

  screens::ScreenSettings out{
      {.name = "world_map.opened", .value = static_cast<double>(opened_)},
      {.name = std::string{ImageSetting}, .value = image_},
      {.name = "world_map.aspect", .value = static_cast<double>(layout.width / layout.height)},
      {.name = "world_map.here_key", .value = hereKey(scene, herePlace)},
      {.name = "world_map.area_key",
       .value = here ? localization::mapNameKey(layout.regions[*here].name) : std::string{}},
      {.name = "world_map.marker", .value = marker.has_value()},
      {.name = "world_map.marker_x", .value = marker ? percent(marker->u) : 0.0},
      {.name = "world_map.marker_y", .value = marker ? percent(marker->v) : 0.0},
      {.name = "world_map.regions", .value = static_cast<double>(layout.regions.size())},
      {.name = "world_map.exits", .value = static_cast<double>(exits.size())},
  };
  for (std::size_t i = 0; i < layout.regions.size(); ++i) {
    const WorldMapRegion& region = layout.regions[i];
    const ui::WorldMapPoint at = ui::locateOnWorldMap(
        {.width = layout.width, .height = layout.height, .areas = {}, .roads = {}}, region.x,
        region.y);
    const bool exit = std::ranges::any_of(
        exits, [i](const WorldMapExit& place) { return place.region == i && place.region; });
    out.push_back({.name = screens::listEntryName(RegionList, i, "name"),
                   .value = localization::mapNameKey(region.name)});
    out.push_back({.name = screens::listEntryName(RegionList, i, "x"), .value = percent(at.u)});
    out.push_back({.name = screens::listEntryName(RegionList, i, "y"), .value = percent(at.v)});
    out.push_back(
        {.name = screens::listEntryName(RegionList, i, "known"), .value = painting_.known()[i]});
    out.push_back({.name = screens::listEntryName(RegionList, i, "here"), .value = here == i});
    out.push_back({.name = screens::listEntryName(RegionList, i, "exit"), .value = exit});
  }
  addPlayers(out, maps, here);
  for (std::size_t i = 0; i < exits.size(); ++i) {
    const std::optional<std::size_t> region = exits[i].region;
    out.push_back({.name = screens::listEntryName(ExitList, i, "name"),
                   .value = localization::mapNameKey(exits[i].place)});
    // The area's name too when the place is not the area itself (Lava Cave, in the Drill Tunnel).
    const bool sameName = region && layout.regions[*region].name == exits[i].place;
    out.push_back({.name = screens::listEntryName(ExitList, i, "area"),
                   .value = region && !sameName && region != here
                                ? localization::mapNameKey(layout.regions[*region].name)
                                : std::string{}});
  }
  return out;
}

} // namespace dwe::app
