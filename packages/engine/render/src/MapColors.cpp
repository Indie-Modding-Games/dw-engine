#include <CoreLog.hpp>
#include <MapColors.hpp>

#include <map/MapTexels.hpp>

#include <algorithm>
#include <cmath>

namespace dwe::render {

namespace {

// Each colour of two palette rows mixed, `fade` of the way from `from` to `to`.
std::vector<assets::PaletteColor> mixedRow(std::span<const assets::PaletteColor> from,
                                           std::span<const assets::PaletteColor> to, double fade) {
  const auto mix = [fade](std::uint8_t lhs, std::uint8_t rhs) {
    return static_cast<std::uint8_t>(
        std::lround(std::lerp(static_cast<double>(lhs), static_cast<double>(rhs), fade)));
  };
  std::vector<assets::PaletteColor> row(PaletteColors);
  for (std::size_t color = 0; color < PaletteColors; ++color) {
    row[color] = {.red = mix(from[color].red, to[color].red),
                  .green = mix(from[color].green, to[color].green),
                  .blue = mix(from[color].blue, to[color].blue),
                  .alpha = mix(from[color].alpha, to[color].alpha)};
  }
  return row;
}

} // namespace

core::Result<void> MapColors::load(std::span<const std::vector<assets::PaletteColor>> palettes,
                                   std::size_t variant) {
  // A row per variant and the snapshot row, a copy of the first until a fade is interrupted.
  for (const std::vector<assets::PaletteColor>& palette : palettes) {
    rows_.push_back(paletteRow(palette));
  }
  rows_.push_back(rows_.front());
  std::vector<assets::PaletteColor> texels;
  texels.reserve(rows_.size() * PaletteColors);
  for (const std::vector<assets::PaletteColor>& row : rows_) {
    texels.insert(texels.end(), row.begin(), row.end());
  }
  auto texture = renderer_->createTexture(
      {.width = PaletteColors, .height = static_cast<std::uint32_t>(rows_.size())},
      std::as_bytes(std::span{texels}));
  if (!texture) {
    return std::unexpected{texture.error()};
  }
  texture_ = *texture;
  fade_.reset(palettes.size(), static_cast<std::uint32_t>(std::min(variant, palettes.size() - 1)));
  return {};
}

void MapColors::release() {
  if (texture_.valid()) {
    renderer_->destroyTexture(texture_);
  }
  texture_ = {};
  rows_.clear();
}

void MapColors::setVariant(std::size_t variant, double fadeSeconds) {
  if (rows_.empty()) {
    return;
  }
  const auto target = static_cast<std::uint32_t>(std::min(variant, rows_.size() - 2));
  fade_.setVariant(target, fadeSeconds, [this] { return writeSnapshot(); });
}

bool MapColors::writeSnapshot() {
  const std::size_t snapshotRow = rows_.size() - 1;
  rows_[snapshotRow] = mixedRow(rows_[fade_.fromRow()], rows_[fade_.toRow()], fade_.shown());
  const auto written = renderer_->queueTextureUpdate(
      texture_,
      {.x = 0, .y = static_cast<std::int32_t>(snapshotRow), .width = PaletteColors, .height = 1},
      std::as_bytes(std::span{rows_[snapshotRow]}));
  if (!written) {
    core::logWarning("map: cannot update the palette snapshot: {}", written.error().message);
    return false;
  }
  return true;
}

std::vector<assets::PaletteColor> MapColors::shownPalette() const {
  const double fade = fade_.shown();
  if (fade >= 1.0) {
    return rows_[fade_.toRow()];
  }
  return mixedRow(rows_[fade_.fromRow()], rows_[fade_.toRow()], fade);
}

std::span<const std::vector<assets::PaletteColor>> MapColors::variants() const {
  return std::span{rows_}.first(rows_.empty() ? 0 : rows_.size() - 1);
}

} // namespace dwe::render
