#pragma once

#include <UiMinimap.hpp>
#include <UiMinimapGround.hpp>

#include <atomic>
#include <cstdint>
#include <list>
#include <memory>
#include <string>
#include <thread>

#include "rml_interfaces.hpp"

namespace dwe::ui {

// The ground of the map shown, painted once for each look and size a document draws it with, on a
// thread of its own. Everything here is called from the UI's thread.
class MinimapPaintings {
public:
  // Shows a map in place of the one shown, with its paintings.
  void show(MinimapGrid grid, const MinimapStage& stage, TextureSources& sources);
  void clear();
  // Lets go of the paintings no document drew lately; between frames, as their textures go too.
  void tidy();
  // The texture source of the ground for a disc of `radius` pixels; the nearest one there is, or
  // empty, while it is being painted.
  [[nodiscard]] const std::string& source(const MinimapGroundStyle& style, float radius);

private:
  struct Work {
    assets::Image image;
    std::atomic<bool> done = false;
  };
  struct Painting {
    MinimapGroundStyle style;
    int pixelsPerCell = 1;
    std::string source;
    std::uint64_t used = 0;
    std::shared_ptr<Work> work;
    std::jthread thread;
  };

  void collect(Painting& painting);
  void release(const Painting& painting);
  [[nodiscard]] int pixelsPerCell(float radius) const;

  std::shared_ptr<const MinimapGrid> grid_;
  MinimapStage stage_;
  TextureSources* sources_ = nullptr;
  std::list<Painting> paintings_;
  std::uint64_t uses_ = 0;
  int made_ = 0;
};

} // namespace dwe::ui
