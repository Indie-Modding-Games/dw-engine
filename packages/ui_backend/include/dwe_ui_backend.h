/* dwe_ui_backend.h - the interface between dw-engine (the host) and a UI backend
 * (docs/architecture/modules.md#c-header): the host's half in dwe_ui_host.h, the backend's
 * table and its entry here. C99; besides <stdint.h> and <stddef.h> it only needs dwe_ui_host.h and
 * dwe_ui_types.h, next to it. */
#ifndef DWE_UI_BACKEND_H
#define DWE_UI_BACKEND_H

#include <stdint.h>

#include "dwe_ui_host.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ---- what the backend gives the host ----------------------------------------------------------
 */
enum {
  DWE_UI_PROVIDES_INSPECT = 1 << 0,
  DWE_UI_PROVIDES_ADDONS = 1 << 1,
  DWE_UI_PROVIDES_SKINS = 1 << 2,
  DWE_UI_PROVIDES_RELOAD = 1 << 3,
  DWE_UI_PROVIDES_EVAL = 1 << 4
};
typedef struct dwe_ui_backend_info {
  uint32_t size;
  uint32_t abi;
  const char* name; /* "rmlui", "orion", "recording" */
  const char* version;
  dwe_ui_api_range ui_api;   /* the contract versions the backend implements */
  uint32_t contract_hash;    /* 0 any, else the host's contract hash */
  dwe_ui_caps requires_caps; /* the host must have all of them */
  dwe_ui_caps uses_caps;     /* used when present */
  uint64_t provides;         /* DWE_UI_PROVIDES_* */
} dwe_ui_backend_info;

enum { DWE_UI_CREATE_HOT_RELOAD = 1 << 0, DWE_UI_CREATE_HEADLESS = 1 << 1 };
typedef struct dwe_ui_create {
  uint32_t size;
  int32_t width, height;
  float scale;
  uint32_t flags;          /* DWE_UI_CREATE_* */
  const char* pack_folder; /* "ui" or "ui/addons/<id>": the UI's manifest */
  uint32_t pack_folder_len;
  uint64_t limits[8]; /* script budgets: memory, instructions per call, deadline ms */
} dwe_ui_create;

/* Pushed whenever one of them changes. */
typedef struct dwe_ui_look {
  uint32_t size;
  int32_t width, height;
  float scale;
  uint32_t text_font;
  uint32_t smooth_pictures;
  uint32_t reduced_motion;
  char language[16];
  char skin[32];
} dwe_ui_look;

typedef struct dwe_ui_backend dwe_ui_backend;
struct dwe_ui_dev_api;

/* The backend's calls in groups, as the facets of ui::Backend. Every frame, in this order: events,
 * tick per logic tick, update, draw_list. settings_changed comes when the game changed settings: as
 * soon as it does (dwe, so documents see each change in order) or once before update. A name
 * several screens have changes under its first screen's entry; the host answers for any of them. An
 * event's fields are those of its result in the contract: a field's key.entry is its place in
 * result_fields, from 1. */
typedef struct dwe_ui_frame_api {
  uint32_t size;
  int (*event)(dwe_ui_backend* backend, const dwe_ui_event* event); /* 1 taken */
  void (*tick)(dwe_ui_backend* backend, const uint8_t* nav_steps, uint32_t count, uint32_t device,
               double seconds);
  void (*settings_changed)(dwe_ui_backend* backend, const dwe_ui_key* keys, uint32_t count);
  uint32_t (*fire_event)(dwe_ui_backend* backend, dwe_ui_key event, const dwe_ui_field* fields,
                         uint32_t count);
  void (*update)(dwe_ui_backend* backend, double seconds);
  int (*draw_list)(dwe_ui_backend* backend, dwe_ui_draw_list* out); /* until the next update */
  int (*captures_input)(const dwe_ui_backend* backend);
  int (*has_modal)(const dwe_ui_backend* backend);
  void (*directions_free)(dwe_ui_backend* backend, int free_directions);
  uint32_t (*prompt_actions)(const dwe_ui_backend* backend, uint8_t* out, uint32_t cap);
  int (*editing_field)(const dwe_ui_backend* backend, dwe_ui_rect* out);
} dwe_ui_frame_api;

#define DWE_UI_NO_SCREEN UINT32_MAX

/* Screens, by their index in the contract's screen list. The arguments of `open` have the keys of
 * that screen's ARGUMENT entries. */
typedef struct dwe_ui_screen_api {
  uint32_t size;
  int (*open)(dwe_ui_backend* backend, uint32_t screen, int modal, const dwe_ui_field* args,
              uint32_t count);
  void (*close)(dwe_ui_backend* backend, uint32_t screen);
  int (*is_open)(const dwe_ui_backend* backend, uint32_t screen);
  /* The screen the menu step opens; DWE_UI_NO_SCREEN while it opens none. */
  void (*set_menu_screen)(dwe_ui_backend* backend, uint32_t screen);
  void (*set_menu_shut)(dwe_ui_backend* backend, int shut);
} dwe_ui_screen_api;

/* The look the host pushes and the skins (PROVIDES_SKINS); ids separated by \n. */
typedef struct dwe_ui_look_api {
  uint32_t size;
  void (*set_look)(dwe_ui_backend* backend, const dwe_ui_look* look);
  uint32_t (*skins)(const dwe_ui_backend* backend, char* out, uint32_t cap);
  int (*set_skin)(dwe_ui_backend* backend, const char* id, uint32_t len);
} dwe_ui_look_api;

/* The typed feeds of the HUD. */
typedef struct dwe_ui_hud_api {
  uint32_t size;
  /* The field's grid and the TEXTKEY of its map's name (id_text), 0 for none. */
  void (*minimap)(dwe_ui_backend* backend, const dwe_ui_minimap_grid* grid, uint32_t map_name_key);
  void (*markers)(dwe_ui_backend* backend, const dwe_ui_marker* player,
                  const dwe_ui_marker* partner, const dwe_ui_marker* enemies, uint32_t n_enemies,
                  const dwe_ui_marker* items, uint32_t n_items);
  uint32_t (*set_image)(dwe_ui_backend* backend, const char* name, uint32_t len,
                        const dwe_ui_image* image);
  void (*set_split)(dwe_ui_backend* backend, int enabled, uint32_t home_screen, int touch_fan);
  /* ABI 1.8 */
  void (*minimap_marks)(dwe_ui_backend* backend, const dwe_ui_minimap_mark* marks, uint32_t count);
} dwe_ui_hud_api;

/* Community UIs (PROVIDES_ADDONS). */
typedef struct dwe_ui_addon_api {
  uint32_t size;
  int (*use)(dwe_ui_backend* backend, const char* folder, uint32_t len, char* error, uint32_t cap);
  void (*use_default)(dwe_ui_backend* backend);
} dwe_ui_addon_api;

/* The backend's table. A group the backend lacks is NULL. */
typedef struct dwe_ui_backend_api {
  uint32_t size;
  dwe_ui_backend_info info;
  int (*create)(const dwe_ui_host* host, const dwe_ui_create* config, dwe_ui_backend** out,
                char* error, uint32_t error_cap);
  /* The host's tables still answer in here and settings read as before, but the game takes nothing
   * more: query, action, command and report give 0. */
  void (*destroy)(dwe_ui_backend* backend);
  const dwe_ui_frame_api* frame;
  const dwe_ui_screen_api* screens;
  const dwe_ui_look_api* look;
  const dwe_ui_hud_api* hud;
  const dwe_ui_addon_api* addons;
  /* development (PROVIDES_INSPECT, RELOAD, EVAL) */
  const struct dwe_ui_dev_api* dev;
  /* DWE_UI_CAP_FILES_ASYNC: a read_async the host finished */
  void (*file_ready)(dwe_ui_backend* backend, uint64_t request, int ok, const uint8_t* data,
                     uint64_t size);
  /* ABI 1.1: the table of an extension by its name (dwe_ui_documents.h); NULL when the backend has
   * none of that name. */
  const void* (*extension)(const char* name, uint32_t length);
} dwe_ui_backend_api;

typedef struct dwe_ui_dev_api {
  uint32_t size;
  void (*reload_changed)(dwe_ui_backend* backend);
  int (*element_rect)(const dwe_ui_backend* backend, const char* screen, const char* id,
                      dwe_ui_rect* out);
  uint32_t (*drawn_rects)(const dwe_ui_backend* backend, const char* except_screen,
                          dwe_ui_rect* out, uint32_t cap);
  uint32_t (*text)(const dwe_ui_backend* backend, const char* screen, const char* id, char* out,
                   uint32_t cap);
  uint32_t (*overflowing_texts)(const dwe_ui_backend* backend, char* out_json, uint32_t cap);
  int (*eval)(dwe_ui_backend* backend, const char* screen, const char* fn, const char* arg,
              char* error, uint32_t cap);
} dwe_ui_dev_api;

/* ---- entry points -------------------------------------------------------------------------------
 * Plugin: the host loads the file and resolves this symbol. 0 and *out set to a static table, else
 * the reason in `error`. Pure: it only checks the versions and the host's caps; create does the
 * work. A statically linked backend exports the same function with its name as suffix
 * (dwe_ui_backend_entry_recording) and the host calls it directly. */
typedef int (*dwe_ui_backend_entry_fn)(uint32_t host_abi, const dwe_ui_host* host,
                                       const dwe_ui_backend_api** out, char* error,
                                       uint32_t error_cap);
DWE_UI_API int dwe_ui_backend_entry(uint32_t host_abi, const dwe_ui_host* host,
                                    const dwe_ui_backend_api** out, char* error,
                                    uint32_t error_cap);

#ifdef __cplusplus
}
#endif

#endif /* DWE_UI_BACKEND_H */
