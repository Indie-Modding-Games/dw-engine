#pragma once

#include <AssetsTexture.hpp>
#include <Renderer.hpp>
#include <VirtualFileSystem.hpp>

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::app {

// The world map's pictures from the packs, read off the frame and put on the GPU one a frame. What
// stops being drawn is let go. The renderer and the files must outlive it.
class WorldMapArt {
public:
  WorldMapArt(render::Renderer& renderer, const assets::VirtualFileSystem& files);
  WorldMapArt(const WorldMapArt&) = delete;
  WorldMapArt& operator=(const WorldMapArt&) = delete;
  WorldMapArt(WorldMapArt&&) = delete;
  WorldMapArt& operator=(WorldMapArt&&) = delete;
  ~WorldMapArt();

  // Asks for a picture and never lets it go: the ones the map cannot open without.
  void keep(std::string_view image);
  // The texture of a picture, or nothing while it is on its way or when no pack has it.
  [[nodiscard]] std::optional<std::uint32_t> find(std::string_view image);

  // Once a frame, before it is drawn: takes in what was read and lets go what was not drawn for a
  // while.
  void update();
  // Lets go everything but what `keep` asked for.
  void letGo();

private:
  struct Piece {
    std::optional<rhi::TextureId> texture;
    std::uint64_t drawn = 0;
    bool kept = false;
  };
  class Reader;

  // The piece of a picture; it is asked for the first time.
  Piece& ask(std::string_view image);
  void put(Piece& piece, std::string_view image, const assets::TextureData& data);

  render::Renderer* renderer_;
  const assets::VirtualFileSystem* files_;
  std::unique_ptr<Reader> reader_;
  std::map<std::string, Piece, std::less<>> pieces_;
  std::uint64_t frame_ = 0;
};

} // namespace dwe::app
