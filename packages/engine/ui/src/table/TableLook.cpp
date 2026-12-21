#include <algorithm>
#include <array>
#include <cmath>
#include <ranges>
#include <string>

#include "table/TableCalls.hpp"

namespace dwe::ui {
namespace {

// A name into a look's fixed field, cut to fit and ended.
template <std::size_t Size>
void copyName(std::string_view text, char (&out)[Size]) {
  std::ranges::fill(out, '\0');
  std::ranges::copy(text.substr(0, Size - 1), std::begin(out));
}

std::int32_t q16(float value) {
  return static_cast<std::int32_t>(std::lround(value * 65536.0F));
}

dwe_ui_marker markerOf(const MinimapMarker& marker) {
  return {.x_q16 = q16(marker.x),
          .z_q16 = q16(marker.z),
          .facing_x_q16 = q16(marker.facingX),
          .facing_z_q16 = q16(marker.facingZ)};
}

std::vector<dwe_ui_marker> markersOf(std::span<const MinimapMarker> markers) {
  std::vector<dwe_ui_marker> made;
  made.reserve(markers.size());
  std::ranges::transform(markers, std::back_inserter(made), markerOf);
  return made;
}

} // namespace

TableLook::TableLook(TableLink& link, int width, int height, float scale)
    : link_{&link}, look_{.size = sizeof(dwe_ui_look),
                          .width = width,
                          .height = height,
                          .scale = scale,
                          .text_font = 0,
                          .smooth_pictures = 0,
                          .reduced_motion = 0,
                          .language = {},
                          .skin = {}} {
  push();
}

void TableLook::resize(int width, int height) {
  look_.width = width;
  look_.height = height;
  push();
}

void TableLook::setScale(float scale) {
  look_.scale = scale;
  push();
}

void TableLook::setTextFont(TextFont font) {
  font_ = font;
  look_.text_font = static_cast<std::uint32_t>(font);
  push();
}

std::string_view TableLook::language() const {
  const dwe_ui_host& host = *link_->host;
  if (host.text == nullptr) {
    return {};
  }
  std::uint32_t length = 0;
  const char* language = host.text->language(host.user, &length);
  return language == nullptr ? std::string_view{} : std::string_view{language, length};
}

std::vector<std::string> TableLook::offeredSkins() const {
  const dwe_ui_look_api* look = link_->api().look;
  if (look == nullptr || look->skins == nullptr) {
    return {};
  }
  std::array<char, 1024> buffer{};
  const std::uint32_t length =
      look->skins(link_->backend(), buffer.data(), static_cast<std::uint32_t>(buffer.size()));
  const std::string_view all{buffer.data(), std::min<std::size_t>(length, buffer.size())};
  std::vector<std::string> skins;
  for (const auto skin : std::views::split(all, '\n')) {
    if (!skin.empty()) {
      skins.emplace_back(skin.begin(), skin.end());
    }
  }
  return skins;
}

core::Result<void> TableLook::setSkin(std::string_view id) {
  const dwe_ui_look_api* look = link_->api().look;
  if (look == nullptr || look->set_skin == nullptr ||
      look->set_skin(link_->backend(), id.data(), static_cast<std::uint32_t>(id.size())) == 0) {
    return std::unexpected{core::Error{std::string{"the backend has no skin "} + std::string{id}}};
  }
  copyName(id, look_.skin);
  return {};
}

void TableLook::setSmoothPictures(bool smooth) {
  look_.smooth_pictures = smooth ? 1U : 0U;
  push();
}

void TableLook::push() {
  copyName(language(), look_.language);
  if (const dwe_ui_look_api* look = link_->api().look; look != nullptr && look->set_look) {
    look->set_look(link_->backend(), &look_);
  }
}

void TableHud::setMinimap(const MinimapGrid& grid, std::string_view /*mapNameKey*/) {
  std::vector<std::uint8_t> cells(grid.cells.size());
  std::ranges::transform(grid.cells, cells.begin(),
                         [](MinimapCell cell) { return static_cast<std::uint8_t>(cell); });
  const dwe_ui_minimap_grid made{.size = sizeof(dwe_ui_minimap_grid),
                                 .columns = grid.columns,
                                 .rows = grid.rows,
                                 .cells = cells.data(),
                                 .cell_size_q16 = q16(grid.cellSize),
                                 .origin_x_q16 = q16(grid.originX),
                                 .origin_z_q16 = q16(grid.originZ)};
  if (const dwe_ui_hud_api* hud = link_->api().hud; hud != nullptr) {
    hud->minimap(link_->backend(), &made, 0);
  }
}

void TableHud::setMinimapMarkers(const MinimapMarker& player,
                                 const std::optional<MinimapMarker>& partner,
                                 std::span<const MinimapMarker> enemies,
                                 std::span<const MinimapMarker> items) {
  const dwe_ui_marker playerMarker = markerOf(player);
  const std::optional<dwe_ui_marker> partnerMarker =
      partner ? std::optional{markerOf(*partner)} : std::nullopt;
  const std::vector<dwe_ui_marker> enemyMarkers = markersOf(enemies);
  const std::vector<dwe_ui_marker> itemMarkers = markersOf(items);
  const dwe_ui_hud_api* hud = link_->api().hud;
  if (hud == nullptr) {
    return;
  }
  hud->markers(link_->backend(), &playerMarker, partnerMarker ? &*partnerMarker : nullptr,
               enemyMarkers.data(), static_cast<std::uint32_t>(enemyMarkers.size()),
               itemMarkers.data(), static_cast<std::uint32_t>(itemMarkers.size()));
}

std::string TableHud::setGeneratedImage(std::string_view name, assets::Image image) {
  const dwe_ui_image made{.size = sizeof(dwe_ui_image),
                          .width = image.width,
                          .height = image.height,
                          .rgba = reinterpret_cast<const std::uint8_t*>(image.pixels.data()),
                          .drawn_width = image.width,
                          .drawn_height = image.height};
  if (const dwe_ui_hud_api* hud = link_->api().hud; hud != nullptr) {
    std::ignore = hud->set_image(link_->backend(), name.data(),
                                 static_cast<std::uint32_t>(name.size()), &made);
  }
  return std::string{name};
}

void TableHud::setSplit(const ScreenSplit& split) {
  split_ = split.panelHeight > 0;
  pushSplit();
}

void TableHud::setPanelHome(std::string_view name) {
  home_ = link_->store->keys().screen(name).value_or(0);
  pushSplit();
}

void TableHud::setTouchFan(bool open) {
  fan_ = open;
  pushSplit();
}

void TableHud::pushSplit() {
  if (const dwe_ui_hud_api* hud = link_->api().hud; hud != nullptr) {
    hud->set_split(link_->backend(), split_ ? 1 : 0, home_, fan_ ? 1 : 0);
  }
}

} // namespace dwe::ui
