#pragma once

#include <CoreError.hpp>
#include <MapImages.hpp>
#include <MapLayeredTextures.hpp>
#include <RenderMapScene.hpp>

#include <future>
#include <optional>
#include <string>
#include <string_view>

namespace dwe::assets {
class VirtualFileSystem;
} // namespace dwe::assets

namespace dwe::app {

struct FieldCore;

// The map being changed to, read on a thread of its own while the screen fades out. Destroying it
// waits for the thread: the files must outlive it.
class MapReadAhead {
public:
  // Off on a device short of memory, which would hold two maps at once: then none is started.
  void allow(bool allowed) { allowed_ = allowed; }
  // Starts reading a map; false if it is the one already under way.
  bool start(const assets::VirtualFileSystem& files, std::string_view mapId, assets::MapArt art);
  // Uploads one more picture of the map's layers, once it is read.
  void upload(render::MapLayeredTextures& into);
  // The map read, waiting for it; nothing if another one, or none, was started.
  std::optional<core::Result<render::MapSceneData>> take(std::string_view mapId,
                                                         assets::MapArt art);
  void drop() { reading_.reset(); }

private:
  struct Reading {
    std::string map;
    assets::MapArt art;
    std::future<core::Result<render::MapSceneData>> coming;
    std::optional<core::Result<render::MapSceneData>> scene;
  };

  bool allowed_ = true;
  std::optional<Reading> reading_;
};

// While a map change fades out, its map is read, and its pictures go up one a call: once a tick.
void readAhead(FieldCore& core);

} // namespace dwe::app
