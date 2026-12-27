/* dwe_ui_documents.h - an extension of dwe_ui_backend.h for a backend whose screens are documents
 * loaded by name, as the classic RmlUi + Lua UI's (docs/architecture/modules.md#c-header).
 * The core table names screens by their contract index and leaves documents, element queries and
 * plugins out; a backend that has them hands this table from its `extension` call, and a host that
 * knows it reaches them there. Values exact as the backend keeps them: floats stay floats. C99. */
#ifndef DWE_UI_DOCUMENTS_H
#define DWE_UI_DOCUMENTS_H

#include <stdint.h>

#include "dwe_ui_backend.h"

#ifdef __cplusplus
extern "C" {
#endif

#define DWE_UI_DOCUMENTS_EXTENSION "dwe_ui_documents_1"

/* A UTF-8 slice valid during the call. */
typedef struct dwe_ui_slice {
  const char* data;
  uint32_t length;
} dwe_ui_slice;
/* A named value: the arguments a screen is shown with, an event's table. */
typedef struct dwe_ui_named_value {
  dwe_ui_slice name;
  dwe_ui_value value;
} dwe_ui_named_value;
typedef struct dwe_ui_rect_f {
  float left, top, right, bottom;
} dwe_ui_rect_f;
/* Calls that answer with a text write it into `out` and return the bytes it takes; `out` holds it
 * when that is not more than `cap`. Lists of texts are separated by \n. */

/* Platform events with their exact values; RESIZE carries the size in width and height. */
enum { DWE_UI_DOC_EV_RESIZE = 100 };
typedef struct dwe_ui_doc_event {
  uint32_t size;
  uint32_t
      type;   /* DWE_UI_EV_POINTER_MOVE, _DOWN, _UP, _WHEEL, _FOCUS_LOST or DWE_UI_DOC_EV_RESIZE */
  float x, y; /* pointer position, or wheel steps */
  uint32_t button;
  int32_t width, height;
} dwe_ui_doc_event;

typedef struct dwe_ui_doc_frame_api {
  uint32_t size;
  int (*event)(dwe_ui_backend* backend, const dwe_ui_doc_event* event); /* 1 taken */
  uint32_t (*prompt_actions)(const dwe_ui_backend* backend, char* out, uint32_t cap);
  uint32_t (*fire_event)(dwe_ui_backend* backend, dwe_ui_slice event,
                         const dwe_ui_named_value* fields, uint32_t count);
  /* A setting the contract does not name, which has no key for settings_changed: its new value. */
  void (*set_setting)(dwe_ui_backend* backend, const dwe_ui_named_value* setting);
} dwe_ui_doc_frame_api;

typedef struct dwe_ui_doc_screens_api {
  uint32_t size;
  int (*load)(dwe_ui_backend* backend, dwe_ui_slice name, dwe_ui_slice document, char* error,
              uint32_t cap);
  void (*show)(dwe_ui_backend* backend, dwe_ui_slice name, int modal,
               const dwe_ui_named_value* arguments, uint32_t count);
  void (*hide)(dwe_ui_backend* backend, dwe_ui_slice name);
  int (*is_open)(const dwe_ui_backend* backend, dwe_ui_slice name);
  void (*map)(dwe_ui_backend* backend, dwe_ui_slice screen, dwe_ui_slice document);
  void (*clear_map)(dwe_ui_backend* backend);
  uint32_t (*document_of)(const dwe_ui_backend* backend, dwe_ui_slice screen, char* out,
                          uint32_t cap);
  void (*set_menu)(dwe_ui_backend* backend, dwe_ui_slice name);
  void (*set_menu_shut)(dwe_ui_backend* backend, int shut);
  void (*reload_changed)(dwe_ui_backend* backend);
  int (*call_script)(dwe_ui_backend* backend, dwe_ui_slice document, dwe_ui_slice function,
                     const dwe_ui_slice* arguments, uint32_t count, char* error, uint32_t cap);
} dwe_ui_doc_screens_api;

typedef struct dwe_ui_doc_look_api {
  uint32_t size;
  void (*resize)(dwe_ui_backend* backend, int32_t width, int32_t height);
  void (*set_scale)(dwe_ui_backend* backend, float scale);
  float (*scale)(const dwe_ui_backend* backend);
  float (*dp_ratio)(const dwe_ui_backend* backend);
  void (*set_text_font)(dwe_ui_backend* backend, uint32_t font);
  uint32_t (*text_font)(const dwe_ui_backend* backend);
  int (*fonts_draw)(const dwe_ui_backend* backend, dwe_ui_slice text);
  uint32_t (*language)(const dwe_ui_backend* backend, char* out, uint32_t cap);
  void (*refresh_texts)(dwe_ui_backend* backend);
  uint32_t (*skins)(const dwe_ui_backend* backend, char* out, uint32_t cap);
  int (*set_skin)(dwe_ui_backend* backend, dwe_ui_slice id, char* error, uint32_t cap);
  uint32_t (*skin)(const dwe_ui_backend* backend, char* out, uint32_t cap);
  uint32_t (*check_skin_documents)(const dwe_ui_backend* backend, char* out, uint32_t cap);
  void (*set_smooth_pictures)(dwe_ui_backend* backend, int smooth);
} dwe_ui_doc_look_api;

typedef struct dwe_ui_minimap_f {
  uint32_t size;
  int32_t columns, rows;
  const uint8_t* cells; /* 0 blocked, 1 walkable, 2 exit */
  float cell_size, origin_x, origin_z;
  const dwe_ui_minimap_picture* picture; /* ABI 1.8; NULL when there is none */
} dwe_ui_minimap_f;
typedef struct dwe_ui_marker_f {
  float x, z, facing_x, facing_z;
} dwe_ui_marker_f;
typedef struct dwe_ui_doc_hud_api {
  uint32_t size;
  void (*minimap)(dwe_ui_backend* backend, const dwe_ui_minimap_f* grid, dwe_ui_slice map_name_key);
  void (*markers)(dwe_ui_backend* backend, const dwe_ui_marker_f* player,
                  const dwe_ui_marker_f* partner, const dwe_ui_marker_f* enemies,
                  uint32_t n_enemies, const dwe_ui_marker_f* items, uint32_t n_items);
  /* The reference the documents draw the image by. */
  uint32_t (*image)(dwe_ui_backend* backend, dwe_ui_slice name, const dwe_ui_image* image,
                    char* out, uint32_t cap);
  void (*split)(dwe_ui_backend* backend, int32_t game_height, int32_t panel_top,
                int32_t panel_height);
  void (*panel_home)(dwe_ui_backend* backend, dwe_ui_slice name);
  void (*touch_fan)(dwe_ui_backend* backend, int open);
  /* ABI 1.8 */
  void (*minimap_marks)(dwe_ui_backend* backend, const dwe_ui_minimap_mark* marks, uint32_t count);
} dwe_ui_doc_hud_api;

/* An addon.yaml as the host read it: a whole UI (type 0) with a document per screen, or a plugin
 * (type 1) with the documents it adds; documents are asset ids. */
typedef struct dwe_ui_addon_desc {
  uint32_t size;
  dwe_ui_slice folder, id, name, version;
  uint32_t type;
  dwe_ui_api_range ui_api;
  const dwe_ui_slice* screen_names;
  const dwe_ui_slice* screen_documents;
  uint32_t screen_count;
  const dwe_ui_slice* documents;
  uint32_t document_count;
} dwe_ui_addon_desc;
typedef struct dwe_ui_doc_addons_api {
  uint32_t size;
  int (*use)(dwe_ui_backend* backend, const dwe_ui_addon_desc* addon, char* error, uint32_t cap);
  void (*use_default)(dwe_ui_backend* backend);
  uint32_t (*current)(const dwe_ui_backend* backend, char* out, uint32_t cap);
  uint32_t (*failures)(const dwe_ui_backend* backend);
  int (*add_plugin)(dwe_ui_backend* backend, const dwe_ui_addon_desc* plugin, char* error,
                    uint32_t cap);
  void (*remove_plugins)(dwe_ui_backend* backend);
  uint32_t (*plugins)(const dwe_ui_backend* backend, char* out, uint32_t cap);
} dwe_ui_doc_addons_api;

/* A text whose box is too small; the slices stay valid until the next overflows call. */
typedef struct dwe_ui_text_overflow {
  dwe_ui_slice document, element, text, box;
  float overflow;
} dwe_ui_text_overflow;
/* Questions about a document's elements, for tests, tools and the developer menu. Lists answer how
 * many there are; `out` holds the first `cap`. */
typedef struct dwe_ui_doc_inspect_api {
  uint32_t size;
  uint32_t (*focused)(const dwe_ui_backend* backend, dwe_ui_slice document, char* out,
                      uint32_t cap);
  uint32_t (*style)(const dwe_ui_backend* backend, dwe_ui_slice document, dwe_ui_slice element,
                    dwe_ui_slice property, char* out, uint32_t cap);
  uint32_t (*text)(const dwe_ui_backend* backend, dwe_ui_slice document, dwe_ui_slice element,
                   char* out, uint32_t cap);
  int (*has_class)(const dwe_ui_backend* backend, dwe_ui_slice document, dwe_ui_slice element,
                   dwe_ui_slice name);
  int (*center)(const dwe_ui_backend* backend, dwe_ui_slice document, dwe_ui_slice element,
                float* x, float* y);
  int (*shown)(const dwe_ui_backend* backend, dwe_ui_slice document, dwe_ui_slice element);
  uint32_t (*overflows)(const dwe_ui_backend* backend, dwe_ui_text_overflow* out, uint32_t cap);
  int (*rect)(const dwe_ui_backend* backend, dwe_ui_slice document, dwe_ui_slice element,
              dwe_ui_rect_f* out);
  int (*drawn_rect)(const dwe_ui_backend* backend, dwe_ui_slice document, dwe_ui_slice element,
                    dwe_ui_rect_f* out);
  uint32_t (*drawn_rects)(const dwe_ui_backend* backend, dwe_ui_slice except_document,
                          dwe_ui_rect_f* out, uint32_t cap);
  uint32_t (*drawn_rects_in)(const dwe_ui_backend* backend, dwe_ui_slice document,
                             dwe_ui_rect_f* out, uint32_t cap);
  uint32_t (*drawn_rects_of)(const dwe_ui_backend* backend, dwe_ui_slice document,
                             dwe_ui_slice element, dwe_ui_rect_f* out, uint32_t cap);
  uint32_t (*drawn_rects_around)(const dwe_ui_backend* backend, dwe_ui_slice document,
                                 dwe_ui_slice element, dwe_ui_rect_f* out, uint32_t cap);
} dwe_ui_doc_inspect_api;

/* The extension's table. A group the backend lacks is NULL. */
typedef struct dwe_ui_documents_api {
  uint32_t size;
  const dwe_ui_doc_frame_api* frame;
  const dwe_ui_doc_screens_api* screens;
  const dwe_ui_doc_look_api* look;
  const dwe_ui_doc_hud_api* hud;
  const dwe_ui_doc_addons_api* addons;
  const dwe_ui_doc_inspect_api* inspect;
} dwe_ui_documents_api;

#ifdef __cplusplus
}
#endif

#endif /* DWE_UI_DOCUMENTS_H */
