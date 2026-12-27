#include <DweUiBackend.hpp>
#include <UiContractScreens.hpp>

#include <cmath>
#include <cstring>
#include <ranges>
#include <span>
#include <string>
#include <tuple>

#include "table/MinimapCalls.hpp"
#include "table/RmlUiTable.hpp"

// The core groups of the RmlUi backend's C table (dwe_ui_backend.h): screens by their contract
// index, settings pulled from the host when it says they changed, the look the host pushes.
namespace dwe::ui::rmlui_table {
namespace {

using ui_backend::Abi;
using ui_backend::writeError;

float fromQ16(std::int32_t value) {
  return static_cast<float>(value) / 65536.0F;
}

int frameEvent(dwe_ui_backend* backend, const dwe_ui_event* event) {
  return pointerEvent(self(backend).backend().frame(), event->type, static_cast<float>(event->x),
                      static_cast<float>(event->y), event->button, static_cast<float>(event->dx),
                      static_cast<float>(event->dy))
             ? 1
             : 0;
}

void tick(dwe_ui_backend* backend, const std::uint8_t* /*steps*/, std::uint32_t /*count*/,
          std::uint32_t /*device*/, double seconds) {
  self(backend).backend().frame().tick(seconds);
}

void settingsChanged(dwe_ui_backend* backend, const dwe_ui_key* keys, std::uint32_t count) {
  Instance& instance = self(backend);
  const dwe_ui_host& host = instance.host();
  for (const dwe_ui_key& key : std::span{keys, count}) {
    const std::string name = instance.keys().name(key);
    if (name.empty() || host.game == nullptr) {
      continue;
    }
    dwe_ui_value value = ui_backend::noValue();
    const bool published = host.game->setting(host.user, key, &value) != 0;
    instance.backend().frame().setSetting(name, published ? uiValueOf(value) : UiValue{});
  }
}

UiArguments fieldsOf(const Instance& instance, const dwe_ui_field* fields, std::uint32_t count) {
  UiArguments arguments;
  for (const dwe_ui_field& field : std::span{fields, fields == nullptr ? 0U : count}) {
    arguments.insert_or_assign(instance.keys().name(field.key), uiValueOf(field.value));
  }
  return arguments;
}

std::uint32_t fireEvent(dwe_ui_backend* backend, dwe_ui_key event, const dwe_ui_field* fields,
                        std::uint32_t count) {
  Instance& instance = self(backend);
  return static_cast<std::uint32_t>(instance.backend().frame().fireEvent(
      instance.keys().name(event), fieldsOf(instance, fields, count)));
}

void update(dwe_ui_backend* backend, double /*seconds*/) {
  self(backend).backend().frame().update();
}

int drawList(dwe_ui_backend* backend, dwe_ui_draw_list* out) {
  *out = self(backend).backend().frame().drawList();
  return 1;
}

int editingField(const dwe_ui_backend* backend, dwe_ui_rect* out) {
  const std::optional<ScreenArea> area = self(backend).backend().frame().editingField();
  if (!area) {
    return 0;
  }
  *out = {.left = area->x,
          .top = area->y,
          .right = area->x + area->width,
          .bottom = area->y + area->height};
  return 1;
}

constexpr dwe_ui_frame_api Frame{
    .size = sizeof(dwe_ui_frame_api),
    .event = frameEvent,
    .tick = tick,
    .settings_changed = settingsChanged,
    .fire_event = fireEvent,
    .update = update,
    .draw_list = drawList,
    .captures_input =
        [](const dwe_ui_backend* backend) {
          return self(backend).backend().frame().capturesInput() ? 1 : 0;
        },
    .has_modal =
        [](const dwe_ui_backend* backend) {
          return self(backend).backend().frame().hasModal() ? 1 : 0;
        },
    .directions_free =
        [](dwe_ui_backend* backend, int free) {
          self(backend).backend().frame().setDirectionsFree(free != 0);
        },
    .prompt_actions = [](const dwe_ui_backend* /*backend*/, std::uint8_t* /*out*/,
                         std::uint32_t /*cap*/) { return 0U; },
    .editing_field = editingField};

std::string screenOf(const dwe_ui_backend* backend, std::uint32_t screen) {
  return std::string{ContractScreens{self(backend).keys().table()}.name(screen)};
}

constexpr dwe_ui_screen_api Screens{
    .size = sizeof(dwe_ui_screen_api),
    .open =
        [](dwe_ui_backend* backend, std::uint32_t screen, int modal, const dwe_ui_field* args,
           std::uint32_t count) {
          const std::string name = screenOf(backend, screen);
          if (name.empty()) {
            return 0;
          }
          Instance& instance = self(backend);
          instance.backend().screens().showScreen(name, modal != 0,
                                                  fieldsOf(instance, args, count));
          return 1;
        },
    .close =
        [](dwe_ui_backend* backend, std::uint32_t screen) {
          self(backend).backend().screens().hideScreen(screenOf(backend, screen));
        },
    .is_open =
        [](const dwe_ui_backend* backend, std::uint32_t screen) {
          return self(backend).backend().screens().isScreenOpen(screenOf(backend, screen)) ? 1 : 0;
        },
    .set_menu_screen =
        [](dwe_ui_backend* backend, std::uint32_t screen) {
          self(backend).backend().screens().setMenuDocument(screenOf(backend, screen));
        },
    .set_menu_shut = [](dwe_ui_backend* backend,
                        int shut) { self(backend).backend().screens().setMenuShut(shut != 0); }};

// The fields of the look that changed since the last push, each applied as its own call.
void setLook(dwe_ui_backend* backend, const dwe_ui_look* look) {
  Instance& instance = self(backend);
  dwe_ui_look& last = instance.look();
  LookCalls& calls = instance.backend().look();
  if (look->width != last.width || look->height != last.height) {
    calls.resize(look->width, look->height);
  }
  if (look->scale != last.scale) {
    calls.setScale(look->scale);
  }
  if (look->text_font != last.text_font) {
    calls.setTextFont(static_cast<TextFont>(look->text_font));
  }
  if (look->smooth_pictures != last.smooth_pictures) {
    calls.setSmoothPictures(look->smooth_pictures != 0);
  }
  if (std::strncmp(look->language, last.language, sizeof(last.language)) != 0) {
    calls.refreshTexts();
  }
  if (look->skin[0] != '\0' && std::strncmp(look->skin, last.skin, sizeof(last.skin)) != 0) {
    std::ignore =
        calls.setSkin(std::string_view{look->skin, strnlen(look->skin, sizeof(look->skin))});
  }
  last = *look;
}

constexpr dwe_ui_look_api Look{
    .size = sizeof(dwe_ui_look_api),
    .set_look = setLook,
    .skins =
        [](const dwe_ui_backend* backend, char* out, std::uint32_t cap) {
          return writtenLines(self(backend).backend().look().offeredSkins(), out, cap);
        },
    .set_skin =
        [](dwe_ui_backend* backend, const char* id, std::uint32_t length) {
          return self(backend).backend().look().setSkin(viewOf(id, length)).has_value() ? 1 : 0;
        }};

MinimapMarker markerOf(const dwe_ui_marker& marker) {
  return {.x = fromQ16(marker.x_q16),
          .z = fromQ16(marker.z_q16),
          .facingX = fromQ16(marker.facing_x_q16),
          .facingZ = fromQ16(marker.facing_z_q16)};
}

std::vector<MinimapMarker> markersOf(const dwe_ui_marker* markers, std::uint32_t count) {
  std::vector<MinimapMarker> made;
  for (const dwe_ui_marker& marker : std::span{markers, markers == nullptr ? 0U : count}) {
    made.push_back(markerOf(marker));
  }
  return made;
}

void minimap(dwe_ui_backend* backend, const dwe_ui_minimap_grid* grid,
             std::uint32_t /*map_name_key*/) {
  MinimapGrid made{.columns = grid->columns,
                   .rows = grid->rows,
                   .cells = {},
                   .cellSize = fromQ16(grid->cell_size_q16),
                   .originX = fromQ16(grid->origin_x_q16),
                   .originZ = fromQ16(grid->origin_z_q16),
                   .picture = minimapPictureOf(*grid)};
  const auto cells = static_cast<std::size_t>(std::max(grid->columns, 0)) *
                     static_cast<std::size_t>(std::max(grid->rows, 0));
  for (const std::uint8_t cell : std::span{grid->cells, grid->cells == nullptr ? 0 : cells}) {
    made.cells.push_back(static_cast<MinimapCell>(cell));
  }
  self(backend).backend().hudFeed().setMinimap(made, {});
}

void markers(dwe_ui_backend* backend, const dwe_ui_marker* player, const dwe_ui_marker* partner,
             const dwe_ui_marker* enemies, std::uint32_t enemyCount, const dwe_ui_marker* items,
             std::uint32_t itemCount) {
  const std::optional<MinimapMarker> partnerMarker =
      partner != nullptr ? std::optional{markerOf(*partner)} : std::nullopt;
  self(backend).backend().hudFeed().setMinimapMarkers(markerOf(*player), partnerMarker,
                                                      markersOf(enemies, enemyCount),
                                                      markersOf(items, itemCount));
}

Image imageOf(const dwe_ui_image& image) {
  Image made{.width = image.width, .height = image.height, .pixels = {}};
  const std::size_t bytes = std::size_t{image.width} * image.height * 4U;
  made.pixels.resize(bytes);
  if (bytes > 0 && image.rgba != nullptr) {
    std::memcpy(made.pixels.data(), image.rgba, bytes);
  }
  return made;
}

constexpr dwe_ui_hud_api Hud{
    .size = sizeof(dwe_ui_hud_api),
    .minimap = minimap,
    .markers = markers,
    .set_image =
        [](dwe_ui_backend* backend, const char* name, std::uint32_t length,
           const dwe_ui_image* image) {
          std::ignore = self(backend).backend().hudFeed().setGeneratedImage(viewOf(name, length),
                                                                            imageOf(*image));
          return 1U;
        },
    .set_split =
        [](dwe_ui_backend* backend, int /*enabled*/, std::uint32_t home, int fan) {
          HudFeedCalls& hud = self(backend).backend().hudFeed();
          hud.setPanelHome(screenOf(backend, home));
          hud.setTouchFan(fan != 0);
        },
    .minimap_marks = minimapMarks};

int create(const dwe_ui_host* host, const dwe_ui_create* config, dwe_ui_backend** out, char* error,
           std::uint32_t cap) {
  auto made = RmlUiBackend::create(
      BackendDesc{.host = host,
                  .width = config->width,
                  .height = config->height,
                  .scale = config->scale,
                  .hotReload = (config->flags & DWE_UI_CREATE_HOT_RELOAD) != 0});
  if (!made) {
    writeError(made.error().message, error, cap);
    return 0;
  }
  auto instance = std::make_unique<Instance>(std::move(*made), *host);
  instance->look() = {.size = sizeof(dwe_ui_look),
                      .width = config->width,
                      .height = config->height,
                      .scale = config->scale,
                      .text_font = 0,
                      .smooth_pictures = 0,
                      .reduced_motion = 0,
                      .language = {},
                      .skin = {}};
  *out = reinterpret_cast<dwe_ui_backend*>(instance.release());
  return 1;
}

const void* extension(const char* name, std::uint32_t length) {
  return viewOf(name, length) == DWE_UI_DOCUMENTS_EXTENSION ? &documents() : nullptr;
}

const dwe_ui_backend_api& coreTable() {
  static const dwe_ui_backend_api Table{
      .size = sizeof(dwe_ui_backend_api),
      .info = {.size = sizeof(dwe_ui_backend_info),
               .abi = Abi,
               .name = "rmlui",
               .version = "1.0.0",
               .ui_api = {.minimum = {.major = CurrentUiApiVersion.major,
                                      .minor = CurrentUiApiVersion.minor,
                                      .patch = 0},
                          .below = {.major = CurrentUiApiVersion.major,
                                    .minor = CurrentUiApiVersion.minor + 1,
                                    .patch = 0}},
               .contract_hash = 0,
               .requires_caps = DWE_UI_CAP_FILES,
               .uses_caps = DWE_UI_CAP_GPU_DRAW | DWE_UI_CAP_CURSOR | DWE_UI_CAP_IMAGE_SMOOTH,
               .provides = DWE_UI_PROVIDES_INSPECT | DWE_UI_PROVIDES_ADDONS |
                           DWE_UI_PROVIDES_SKINS | DWE_UI_PROVIDES_RELOAD | DWE_UI_PROVIDES_EVAL},
      .create = create,
      .destroy = [](dwe_ui_backend* backend) { delete &self(backend); },
      .frame = &Frame,
      .screens = &Screens,
      .look = &Look,
      .hud = &Hud,
      .addons = &coreAddons(),
      .dev = &coreDev(),
      .file_ready = nullptr,
      .extension = extension};
  return Table;
}

} // namespace
} // namespace dwe::ui::rmlui_table

extern "C" int dwe_ui_backend_entry_rmlui(std::uint32_t host_abi, const dwe_ui_host* host,
                                          const dwe_ui_backend_api** out, char* error,
                                          std::uint32_t error_cap) {
  if ((host_abi >> 16U) != (dwe::ui_backend::Abi >> 16U)) {
    dwe::ui_backend::writeError("the RmlUi backend is built for another ABI major", error,
                                error_cap);
    return 1;
  }
  if (host == nullptr || (host->caps & DWE_UI_CAP_FILES) == 0U) {
    dwe::ui_backend::writeError("the RmlUi backend needs the host's files", error, error_cap);
    return 1;
  }
  *out = &dwe::ui::rmlui_table::coreTable();
  return 0;
}
