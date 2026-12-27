#include "markers/MinimapPaintings.hpp"

#include <RmlUi/Core/Core.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <format>
#include <stop_token>
#include <utility>

namespace dwe::ui {
namespace {

constexpr int FewestPixels = 4;
constexpr int MostPixels = 12;
// A painting's longest side: a wide map on a large screen is painted a little smaller than shown.
constexpr int LongestSide = 1280;
// One in use, and the one of the size or look just left.
constexpr std::size_t Kept = 2;

const std::string None;

} // namespace

void MinimapPaintings::show(MinimapGrid grid, const MinimapStage& stage, TextureSources& sources) {
  clear();
  grid_ = std::make_shared<const MinimapGrid>(std::move(grid));
  stage_ = stage;
  sources_ = &sources;
}

void MinimapPaintings::clear() {
  for (Painting& painting : paintings_) {
    painting.thread.request_stop();
    release(painting);
  }
  paintings_.clear();
  grid_.reset();
}

void MinimapPaintings::tidy() {
  while (paintings_.size() > Kept) {
    const auto oldest = std::ranges::min_element(paintings_, {}, &Painting::used);
    release(*oldest);
    paintings_.erase(oldest);
  }
}

const std::string& MinimapPaintings::source(const MinimapGroundStyle& style, float radius) {
  if (grid_ == nullptr) {
    return None;
  }
  const int pixels = pixelsPerCell(radius);
  Painting* other = nullptr;
  Painting* wanted = nullptr;
  for (Painting& painting : paintings_) {
    collect(painting);
    if (painting.style != style) {
      continue;
    }
    if (painting.pixelsPerCell == pixels) {
      wanted = &painting;
    } else if (!painting.source.empty()) {
      other = &painting;
    }
  }
  if (wanted == nullptr) {
    auto work = std::make_shared<Work>();
    wanted = &paintings_.emplace_back(Painting{
        .style = style, .pixelsPerCell = pixels, .source = {}, .work = work, .thread = {}});
    wanted->thread = std::jthread{
        [work, style, pixels, grid = grid_, stage = stage_](const std::stop_token& stop) {
          work->image = paintMinimapGround(*grid, stage, style, pixels, stop);
          work->done.store(true, std::memory_order_release);
        }};
  }
  wanted->used = ++uses_;
  if (wanted->source.empty() && other != nullptr) {
    other->used = uses_;
    return other->source;
  }
  return wanted->source;
}

void MinimapPaintings::collect(Painting& painting) {
  if (painting.work == nullptr || !painting.work->done.load(std::memory_order_acquire)) {
    return;
  }
  const std::string name = std::format("minimap/{}", ++made_);
  sources_->setGenerated(name, std::move(painting.work->image));
  painting.source = std::string{GeneratedPrefix} + name;
  painting.work.reset();
}

void MinimapPaintings::release(const Painting& painting) {
  if (!painting.source.empty()) {
    Rml::ReleaseTexture(painting.source);
    sources_->dropGenerated(painting.source.substr(GeneratedPrefix.size()));
  }
}

int MinimapPaintings::pixelsPerCell(float radius) const {
  const float shown = radius * grid_->cellSize / stage_.viewRadius;
  const int side = std::max({stage_.layout.columns, stage_.layout.rows, 1});
  return std::min(std::clamp(static_cast<int>(std::ceil(shown)), FewestPixels, MostPixels),
                  std::max(LongestSide / side, 1));
}

} // namespace dwe::ui
