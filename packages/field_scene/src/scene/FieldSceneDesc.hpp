#pragma once

#include <AssetsPak.hpp>
#include <Field.hpp>
#include <FieldScriptWarps.hpp>
#include <FigureStore.hpp>
#include <GameClock.hpp>
#include <MapDocument.hpp>
#include <MapImages.hpp>
#include <RenderMapScene.hpp>
#include <UpscaleCache.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>

namespace dwe::app {

struct FieldSceneDesc {
  // The map and exit to start at; field/warps' start when not given.
  std::optional<std::string> startMap;
  std::int32_t startExit = 0;
  // A place on startMap to start at instead of its exit, as a saved game keeps it, and the
  // partner's there (next to the player when not given or taken).
  std::optional<assets::SpawnPoint> startAt;
  std::optional<assets::SpawnPoint> startPartnerAt;
  // Without startMap: the map, by its number in the original, and the exit a new game starts at
  // (map.c: initializeMap), instead of field/warps' start.
  std::optional<std::int32_t> startOriginalMap;
  std::int32_t startOriginalExit = 0;
  // The game clock, whose hour gives the time of day; it must outlive the scene.
  ruleset::GameClock* clock = nullptr;
  // Jump the clock to this time of day instead of keeping its hour.
  std::optional<render::TimeOfDay> time;
  // What the scripts' map changes read of the game, and where the triggers they set go
  // (session/field_facts.hpp). Without facts no script warp is taken.
  // NOLINTNEXTLINE(readability-redundant-member-init): the default lets designated initializers leave it out.
  game::field::GuardFacts facts = {};
  game::field::TriggerWriter writeTrigger = nullptr;
  // Start with free exploration on (game::field::ScriptWarpSetup::explore).
  bool explore = false;
  // The art the start map is drawn with (MapEntry::setArt).
  assets::MapArt mapArt = assets::MapArt::Classic;
  // Whether the device has little memory (MapShown::shortOfMemory).
  bool shortOfMemory = false;
  // Where the maps' moved figures are kept (game::field::Figures); without one none stays moved.
  // It must outlive the scene.
  game::field::FigureStore* figures = nullptr;
  // Where HD scenery's upscaler keeps what it made (render::UpscaleCache); nothing keeps nothing.
  std::shared_ptr<const render::UpscaleCache> upscaleCache = nullptr;
  // The archive of the clips smooth motion draws the base pack's species with; without it they are
  // drawn with their own.
  std::shared_ptr<const assets::PakFileSystem> drawnClips = nullptr;
};
// One co-op guest's field intent for a tick on the host (its commands, by its player id).
struct GuestFieldIntent {
  game::field::PlayerId id = game::field::GuestPlayerId;
  game::field::FieldInput input;
};

} // namespace dwe::app
