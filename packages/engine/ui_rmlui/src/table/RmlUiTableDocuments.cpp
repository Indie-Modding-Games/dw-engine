#include <DweUiBackend.hpp>

#include <cstring>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "table/MinimapCalls.hpp"
#include "table/RmlUiTable.hpp"

// The documents extension of the RmlUi backend's C table (dwe_ui_documents.h): screens as
// documents by name, the look's own calls and the HUD feed with its exact values.
namespace dwe::ui::rmlui_table {
namespace {

int docEvent(dwe_ui_backend* backend, const dwe_ui_doc_event* event) {
  FrameCalls& frame = self(backend).backend().frame();
  const bool taken =
      event->type == DWE_UI_DOC_EV_RESIZE
          ? frame.handleEvent(ViewResized{.width = event->width, .height = event->height})
          : pointerEvent(frame, event->type, event->x, event->y, event->button, event->x, event->y);
  return taken ? 1 : 0;
}

constexpr dwe_ui_doc_frame_api DocFrame{
    .size = sizeof(dwe_ui_doc_frame_api),
    .event = docEvent,
    .prompt_actions =
        [](const dwe_ui_backend* backend, char* out, std::uint32_t cap) {
          return writtenLines(self(backend).backend().frame().promptActions(), out, cap);
        },
    .fire_event =
        [](dwe_ui_backend* backend, dwe_ui_slice event, const dwe_ui_named_value* fields,
           std::uint32_t count) {
          return static_cast<std::uint32_t>(
              self(backend).backend().frame().fireEvent(viewOf(event), argumentsOf(fields, count)));
        },
    .set_setting =
        [](dwe_ui_backend* backend, const dwe_ui_named_value* setting) {
          self(backend).backend().frame().setSetting(viewOf(setting->name),
                                                     uiValueOf(setting->value));
        }};

int docLoad(dwe_ui_backend* backend, dwe_ui_slice name, dwe_ui_slice document, char* error,
            std::uint32_t cap) {
  auto id = AssetId::parse(viewOf(document));
  Result<void> loaded = id ? self(backend).backend().screens().loadDocument(viewOf(name), *id)
                           : Result<void>{std::unexpected{id.error()}};
  if (!loaded) {
    ui_backend::writeError(loaded.error().message, error, cap);
    return 0;
  }
  return 1;
}

int docCallScript(dwe_ui_backend* backend, dwe_ui_slice document, dwe_ui_slice function,
                  const dwe_ui_slice* arguments, std::uint32_t count, char* error,
                  std::uint32_t cap) {
  std::vector<std::string> passed;
  for (const dwe_ui_slice& argument : std::span{arguments, arguments == nullptr ? 0U : count}) {
    passed.emplace_back(viewOf(argument));
  }
  const Result<void> called =
      self(backend).backend().screens().callScript(viewOf(document), viewOf(function), passed);
  if (!called) {
    ui_backend::writeError(called.error().message, error, cap);
    return 0;
  }
  return 1;
}

constexpr dwe_ui_doc_screens_api DocScreens{
    .size = sizeof(dwe_ui_doc_screens_api),
    .load = docLoad,
    .show =
        [](dwe_ui_backend* backend, dwe_ui_slice name, int modal,
           const dwe_ui_named_value* arguments, std::uint32_t count) {
          self(backend).backend().screens().showScreen(viewOf(name), modal != 0,
                                                       argumentsOf(arguments, count));
        },
    .hide = [](dwe_ui_backend* backend,
               dwe_ui_slice name) { self(backend).backend().screens().hideScreen(viewOf(name)); },
    .is_open =
        [](const dwe_ui_backend* backend, dwe_ui_slice name) {
          return self(backend).backend().screens().isScreenOpen(viewOf(name)) ? 1 : 0;
        },
    .map =
        [](dwe_ui_backend* backend, dwe_ui_slice screen, dwe_ui_slice document) {
          self(backend).backend().screens().mapScreen(viewOf(screen), viewOf(document));
        },
    .clear_map =
        [](dwe_ui_backend* backend) { self(backend).backend().screens().clearScreenMap(); },
    .document_of =
        [](const dwe_ui_backend* backend, dwe_ui_slice screen, char* out, std::uint32_t cap) {
          return written(self(backend).backend().screens().screenDocument(viewOf(screen)), out,
                         cap);
        },
    .set_menu =
        [](dwe_ui_backend* backend, dwe_ui_slice name) {
          self(backend).backend().screens().setMenuDocument(viewOf(name));
        },
    .set_menu_shut = [](dwe_ui_backend* backend,
                        int shut) { self(backend).backend().screens().setMenuShut(shut != 0); },
    .reload_changed =
        [](dwe_ui_backend* backend) { self(backend).backend().screens().reloadChanged(); },
    .call_script = docCallScript};

int docSetSkin(dwe_ui_backend* backend, dwe_ui_slice id, char* error, std::uint32_t cap) {
  const Result<void> set = self(backend).backend().look().setSkin(viewOf(id));
  if (!set) {
    ui_backend::writeError(set.error().message, error, cap);
    return 0;
  }
  return 1;
}

LookCalls& lookOf(dwe_ui_backend* backend) {
  return self(backend).backend().look();
}

const LookCalls& lookOf(const dwe_ui_backend* backend) {
  return self(backend).backend().look();
}

constexpr dwe_ui_doc_look_api DocLook{
    .size = sizeof(dwe_ui_doc_look_api),
    .resize = [](dwe_ui_backend* backend, std::int32_t width,
                 std::int32_t height) { lookOf(backend).resize(width, height); },
    .set_scale = [](dwe_ui_backend* backend, float scale) { lookOf(backend).setScale(scale); },
    .scale = [](const dwe_ui_backend* backend) { return lookOf(backend).scale(); },
    .dp_ratio = [](const dwe_ui_backend* backend) { return lookOf(backend).dpRatio(); },
    .set_text_font =
        [](dwe_ui_backend* backend, std::uint32_t font) {
          lookOf(backend).setTextFont(static_cast<TextFont>(font));
        },
    .text_font =
        [](const dwe_ui_backend* backend) {
          return static_cast<std::uint32_t>(lookOf(backend).textFont());
        },
    .fonts_draw = [](const dwe_ui_backend* backend,
                     dwe_ui_slice text) { return lookOf(backend).fontsDraw(viewOf(text)) ? 1 : 0; },
    .language = [](const dwe_ui_backend* backend, char* out,
                   std::uint32_t cap) { return written(lookOf(backend).language(), out, cap); },
    .refresh_texts = [](dwe_ui_backend* backend) { lookOf(backend).refreshTexts(); },
    .skins =
        [](const dwe_ui_backend* backend, char* out, std::uint32_t cap) {
          return writtenLines(lookOf(backend).offeredSkins(), out, cap);
        },
    .set_skin = docSetSkin,
    .skin = [](const dwe_ui_backend* backend, char* out,
               std::uint32_t cap) { return written(lookOf(backend).skin(), out, cap); },
    .check_skin_documents =
        [](const dwe_ui_backend* backend, char* out, std::uint32_t cap) {
          return writtenLines(lookOf(backend).checkSkinDocuments(), out, cap);
        },
    .set_smooth_pictures = [](dwe_ui_backend* backend,
                              int smooth) { lookOf(backend).setSmoothPictures(smooth != 0); }};

MinimapMarker docMarkerOf(const dwe_ui_marker_f& marker) {
  return {.x = marker.x, .z = marker.z, .facingX = marker.facing_x, .facingZ = marker.facing_z};
}

std::vector<MinimapMarker> docMarkersOf(const dwe_ui_marker_f* markers, std::uint32_t count) {
  std::vector<MinimapMarker> made;
  made.reserve(count);
  for (const dwe_ui_marker_f& marker : std::span{markers, markers == nullptr ? 0U : count}) {
    made.push_back(docMarkerOf(marker));
  }
  return made;
}

void docMinimap(dwe_ui_backend* backend, const dwe_ui_minimap_f* grid, dwe_ui_slice mapNameKey) {
  MinimapGrid made{.columns = grid->columns,
                   .rows = grid->rows,
                   .cells = {},
                   .cellSize = grid->cell_size,
                   .originX = grid->origin_x,
                   .originZ = grid->origin_z,
                   .picture = minimapPictureOf(*grid)};
  const std::size_t cells =
      grid->columns > 0 && grid->rows > 0
          ? static_cast<std::size_t>(grid->columns) * static_cast<std::size_t>(grid->rows)
          : 0U;
  made.cells.resize(grid->cells == nullptr ? 0U : cells);
  if (!made.cells.empty()) {
    std::memcpy(made.cells.data(), grid->cells, made.cells.size());
  }
  self(backend).backend().hudFeed().setMinimap(made, viewOf(mapNameKey));
}

void docMarkers(dwe_ui_backend* backend, const dwe_ui_marker_f* player,
                const dwe_ui_marker_f* partner, const dwe_ui_marker_f* enemies,
                std::uint32_t enemyCount, const dwe_ui_marker_f* items, std::uint32_t itemCount) {
  const std::optional<MinimapMarker> partnerMarker =
      partner != nullptr ? std::optional{docMarkerOf(*partner)} : std::nullopt;
  self(backend).backend().hudFeed().setMinimapMarkers(docMarkerOf(*player), partnerMarker,
                                                      docMarkersOf(enemies, enemyCount),
                                                      docMarkersOf(items, itemCount));
}

std::uint32_t docImage(dwe_ui_backend* backend, dwe_ui_slice name, const dwe_ui_image* picture,
                       char* out, std::uint32_t cap) {
  Image made{.width = picture->width, .height = picture->height, .pixels = {}};
  made.pixels.resize(std::size_t{picture->width} * picture->height * 4U);
  if (!made.pixels.empty() && picture->rgba != nullptr) {
    std::memcpy(made.pixels.data(), picture->rgba, made.pixels.size());
  }
  return written(self(backend).backend().hudFeed().setGeneratedImage(viewOf(name), std::move(made)),
                 out, cap);
}

constexpr dwe_ui_doc_hud_api DocHud{
    .size = sizeof(dwe_ui_doc_hud_api),
    .minimap = docMinimap,
    .markers = docMarkers,
    .image = docImage,
    .split =
        [](dwe_ui_backend* backend, std::int32_t gameHeight, std::int32_t panelTop,
           std::int32_t panelHeight) {
          self(backend).backend().hudFeed().setSplit(
              {.gameHeight = gameHeight, .panelTop = panelTop, .panelHeight = panelHeight});
        },
    .panel_home =
        [](dwe_ui_backend* backend, dwe_ui_slice name) {
          self(backend).backend().hudFeed().setPanelHome(viewOf(name));
        },
    .touch_fan = [](dwe_ui_backend* backend,
                    int open) { self(backend).backend().hudFeed().setTouchFan(open != 0); },
    .minimap_marks = minimapMarks};

} // namespace

const dwe_ui_documents_api& documents() {
  static const dwe_ui_documents_api Documents{.size = sizeof(dwe_ui_documents_api),
                                              .frame = &DocFrame,
                                              .screens = &DocScreens,
                                              .look = &DocLook,
                                              .hud = &DocHud,
                                              .addons = &documentAddons(),
                                              .inspect = &documentInspect()};
  return Documents;
}

} // namespace dwe::ui::rmlui_table
