/* dwe_ui_host.h - the host's half of dwe_ui_backend.h (docs/architecture/modules.md#c-header):
 * versions, values, input, drawing and the tables the host gives a backend. C99; include
 * dwe_ui_backend.h, which includes this.
 *
 * Every struct that crosses starts with `uint32_t size` (bytes, set by whoever fills it) and a
 * reader looks only at the fields inside `size`, so a minor version only appends. Strings are
 * (pointer, length) UTF-8 slices valid during the call. Every host call takes the host's `user`
 * first. */
#ifndef DWE_UI_HOST_H
#define DWE_UI_HOST_H

#include <stddef.h>
#include <stdint.h>

#include "dwe_ui_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ---- versions -------------------------------------------------------------------------------
 * The ABI is this header: a major breaks layout or meaning, a minor only appends. The contract's
 * own version (ui_api) is a different axis: what the game publishes, not how it is passed. */
#define DWE_UI_ABI_MAJOR 1
#define DWE_UI_ABI_MINOR 8
#define DWE_UI_ABI_PACK(major, minor) (((uint32_t)(major) << 16) | (uint32_t)(minor))
#define DWE_UI_ABI DWE_UI_ABI_PACK(DWE_UI_ABI_MAJOR, DWE_UI_ABI_MINOR)

#if defined(DWE_UI_PROFILE_PS1)
#define DWE_UI_HAS_F64 0
#define DWE_UI_HAS_STR 0
#else
#define DWE_UI_HAS_F64 1
#define DWE_UI_HAS_STR 1
#endif

#if defined(_WIN32) && defined(DWE_UI_BACKEND_BUILD_DLL)
#define DWE_UI_API __declspec(dllexport)
#elif defined(__GNUC__) || defined(__clang__)
#define DWE_UI_API __attribute__((visibility("default")))
#else
#define DWE_UI_API
#endif

typedef struct dwe_ui_api_version {
  uint32_t major, minor, patch;
} dwe_ui_api_version;
/* From `minimum` up to, not including, `below`. */
typedef struct dwe_ui_api_range {
  dwe_ui_api_version minimum, below;
} dwe_ui_api_range;

/* ---- values ----------------------------------------------------------------------------------
 * A value crosses as its contract kind when it fits it (DWE_UI_CAP_TYPED_VALUES), and as STR or F64
 * when it does not: a name where a text key goes, a number past the kind's range. An ENUM is its
 * place in the entry's id set; a TEXTKEY and an ASSET are ids of the host (id_text), 0 for none. */
typedef struct dwe_ui_value {
  uint8_t kind;  /* DWE_UI_V_* */
  uint8_t flags; /* reserved: 0 */
  uint16_t aux;  /* TEXTKEY: how many arguments follow */
  union {
    int32_t i;  /* INT; FIXED as Q16.16 */
    uint32_t u; /* BOOL 0/1, TEXTKEY, ENUM, ASSET */
#if DWE_UI_HAS_F64
    double d; /* F64 */
#endif
#if DWE_UI_HAS_STR
    struct {
      const char* data;
      uint32_t len;
    } s; /* STR; ANY and TABLE values serialized */
#endif
  } v;
} dwe_ui_value;
typedef struct dwe_ui_field {
  dwe_ui_key key;
  dwe_ui_value value;
} dwe_ui_field;

/* ---- capabilities: what a host provides, instead of #ifdef ------------------------------------
 */
enum {
  DWE_UI_CAP_HEAP = 1 << 0,
  DWE_UI_CAP_FLOAT = 1 << 1,
  DWE_UI_CAP_STRINGS = 1 << 2,
  DWE_UI_CAP_THREADS = 1 << 3,
  DWE_UI_CAP_FILES = 1 << 4,
  DWE_UI_CAP_FILES_ASYNC = 1 << 5,
  DWE_UI_CAP_FILE_WATCH = 1 << 6,
  DWE_UI_CAP_GPU_DRAW = 1 << 7,
  DWE_UI_CAP_DRAW_XFORM4 = 1 << 8,
  DWE_UI_CAP_DRAW_SDF_RECT = 1 << 9,
  DWE_UI_CAP_DRAW_GLYPHS = 1 << 10,
  DWE_UI_CAP_DRAW_STENCIL = 1 << 11,
  DWE_UI_CAP_TEXT_SHAPING = 1 << 12,
  DWE_UI_CAP_POINTER = 1 << 13,
  DWE_UI_CAP_TOUCH = 1 << 14,
  DWE_UI_CAP_GAMEPAD = 1 << 15,
  DWE_UI_CAP_KEYBOARD_TEXT = 1 << 16,
  DWE_UI_CAP_HIGH_DPI = 1 << 17,
  DWE_UI_CAP_HOT_RELOAD = 1 << 18,
  DWE_UI_CAP_DEV_INSPECT = 1 << 19,
  DWE_UI_CAP_IMAGE_SMOOTH = 1 << 20,
  DWE_UI_CAP_SOUND_CUES = 1 << 21,
  DWE_UI_CAP_DYNAMIC_LOAD = 1 << 22,
  DWE_UI_CAP_CURSOR = 1 << 23,
  /* Text keys, enums, assets, whole and fixed point numbers cross as their kinds to a backend that
   * uses this; to any other, as STR and F64. */
  DWE_UI_CAP_TYPED_VALUES = 1 << 24
};
typedef uint64_t dwe_ui_caps;

/* ---- input -------------------------------------------------------------------------------------
 * The game's menu steps, as ui::NavCommand (UiNavigation.hpp). */
enum {
  DWE_UI_NAV_UP,
  DWE_UI_NAV_DOWN,
  DWE_UI_NAV_LEFT,
  DWE_UI_NAV_RIGHT,
  DWE_UI_NAV_CONFIRM,
  DWE_UI_NAV_CANCEL,
  DWE_UI_NAV_MENU,
  DWE_UI_NAV_TAB_PREV,
  DWE_UI_NAV_TAB_NEXT,
  DWE_UI_NAV_BATTLE_STANCE_AGGRESSIVE,
  DWE_UI_NAV_BATTLE_STANCE_HOLD,
  DWE_UI_NAV_BATTLE_STANCE_DISTANCE,
  DWE_UI_NAV_BATTLE_STANCE_DEFEND,
  DWE_UI_NAV_BATTLE_SLOT1,
  DWE_UI_NAV_BATTLE_SLOT2,
  DWE_UI_NAV_BATTLE_SLOT3,
  DWE_UI_NAV_BATTLE_TARGET,
  /* ABI 1.4 */
  DWE_UI_NAV_CARD_CHARGE,
  DWE_UI_NAV_CARD_REDRAW,
  DWE_UI_NAV_CARD_LOOK,
  DWE_UI_NAV_CARD_MENU,
  /* ABI 1.5 */
  DWE_UI_NAV_MAP_ZOOM_IN,
  DWE_UI_NAV_MAP_ZOOM_OUT,
  DWE_UI_NAV_MAP_HOME,
  DWE_UI_NAV_MAP_GOAL,
  DWE_UI_NAV_MAP_FILTERS,
  DWE_UI_NAV_MAP_SEARCH,
  DWE_UI_NAV_MAP_LEGEND,
  DWE_UI_NAV_MAP_FRIEND,
  DWE_UI_NAV_MAP_BACK,
  /* ABI 1.6 */
  DWE_UI_NAV_BATTLE_SLOT4
};
enum { DWE_UI_DEVICE_KEYBOARD_MOUSE, DWE_UI_DEVICE_GAMEPAD, DWE_UI_DEVICE_TOUCH };
/* Raw input, only when the host has the capability and the backend takes it. */
enum {
  DWE_UI_EV_POINTER_MOVE,
  DWE_UI_EV_POINTER_DOWN,
  DWE_UI_EV_POINTER_UP,
  DWE_UI_EV_WHEEL,
  DWE_UI_EV_TOUCH_START,
  DWE_UI_EV_TOUCH_MOVE,
  DWE_UI_EV_TOUCH_END,
  DWE_UI_EV_TOUCH_CANCEL,
  DWE_UI_EV_TEXT,
  DWE_UI_EV_KEY,
  DWE_UI_EV_FOCUS_LOST
};
typedef struct dwe_ui_event {
  uint32_t size;
  uint32_t type;
  int32_t x, y;     /* pixels */
  int32_t dx, dy;   /* wheel or touch delta */
  uint32_t button;  /* pointer button or key code */
  uint64_t finger;  /* touch id */
  const char* text; /* TEXT: UTF-8 */
  uint32_t text_len;
} dwe_ui_event;

/* ---- drawing -----------------------------------------------------------------------------------
 */
typedef uint32_t dwe_ui_tex;  /* a host texture; 0 is none */
typedef uint32_t dwe_ui_geom; /* a host geometry; 0 is none */
/* A vertex of the UI's triangles: pixels, a premultiplied colour and texture coordinates. */
typedef struct dwe_ui_vertex {
  float x, y;
  uint8_t rgba[4];
  float u, v;
} dwe_ui_vertex;
enum { DWE_UI_DRAW_SCISSOR = 1 << 0, DWE_UI_DRAW_SHARP = 1 << 1, DWE_UI_DRAW_XFORM4 = 1 << 2 };
/* Indexed triangles of one geometry. */
typedef struct dwe_ui_draw {
  dwe_ui_geom geom;
  dwe_ui_tex tex;
  float translate[2];  /* pixels */
  float affine[6];     /* 2D affine a b c d e f, identity by default */
  int32_t scissor[4];  /* x y w h, pixels from the top left */
  uint32_t flags;      /* DWE_UI_DRAW_* */
  const float* xform4; /* 16 floats (column-major) with DRAW_XFORM4 */
} dwe_ui_draw;
/* The draws of a frame, owned by the backend until its next update. */
typedef struct dwe_ui_draw_list {
  uint32_t size;
  uint32_t count;
  const dwe_ui_draw* draws;
} dwe_ui_draw_list;

/* ABI 1.8: the map's own picture, small and opaque. A place of the grid (column, row, 1) times the
 * rows of `from_grid` gives u * w, v * w and w, with u and v from 0 to 1 over the picture. */
typedef struct dwe_ui_minimap_picture {
  uint32_t size;
  uint32_t width, height;
  const uint8_t* rgba;
  float from_grid[9];
} dwe_ui_minimap_picture;
typedef struct dwe_ui_minimap_grid {
  uint32_t size;
  int32_t columns, rows;
  const uint8_t* cells; /* 0 blocked, 1 walkable, 2 exit */
  int32_t cell_size_q16;
  int32_t origin_x_q16, origin_z_q16;
  const dwe_ui_minimap_picture* picture; /* ABI 1.8; NULL when there is none */
} dwe_ui_minimap_grid;
/* ABI 1.8: who there is to talk to on the map and the ways out of it. */
enum { DWE_UI_MARK_TALKER = 0, DWE_UI_MARK_SHOP = 1, DWE_UI_MARK_DOOR = 2 };
typedef struct dwe_ui_minimap_mark {
  float x, z;
  uint32_t kind;
  uint32_t pinned; /* out of view it waits on the rim, and is not hidden */
} dwe_ui_minimap_mark;
typedef struct dwe_ui_marker {
  int32_t x_q16, z_q16, facing_x_q16, facing_z_q16;
} dwe_ui_marker;
/* An RGBA image (straight alpha) and the size it takes when drawn. */
typedef struct dwe_ui_image {
  uint32_t size;
  uint32_t width, height;
  const uint8_t* rgba;
  uint32_t drawn_width, drawn_height;
} dwe_ui_image;
typedef struct dwe_ui_rect {
  int32_t left, top, right, bottom;
} dwe_ui_rect;

/* ---- what the host gives the backend ----------------------------------------------------------
 */
enum { DWE_UI_LOG_DEBUG = 0, DWE_UI_LOG_INFO = 1, DWE_UI_LOG_WARNING = 2, DWE_UI_LOG_ERROR = 3 };
typedef struct dwe_ui_host_log {
  uint32_t size;
  void (*write)(void* user, uint32_t level, const char* message, uint32_t length);
} dwe_ui_host_log;

/* The game's side of the contract; the same calls on every tier. */
enum {
  DWE_UI_CUE_MOVE,
  DWE_UI_CUE_CONFIRM,
  DWE_UI_CUE_CANCEL,
  DWE_UI_CUE_BOX_OPEN,
  DWE_UI_CUE_BOX_CLOSE
};
typedef struct dwe_ui_host_contract {
  uint32_t size;
  /* The game's answer for a setting: 1 published (in `out`), 0 not. A STR answer is valid until
   * the next call of the table. */
  int (*setting)(void* user, dwe_ui_key key, dwe_ui_value* out);
  /* UI to game. `from_addon` is 1 for a community document, which the host filters. 0 when full. */
  int (*command)(void* user, dwe_ui_key command, const dwe_ui_value* value, int from_addon);
  /* A state the game reads when it needs it; the latest value of a key wins. */
  int (*report)(void* user, dwe_ui_key report, const dwe_ui_value* value);
  /* A query's answer as rows, 1 when there is one. A row's key.entry is its field's place in the
   * contract's result_fields, from 1, or 0 for the answer itself, and key.index its place in each
   * list around it, outermost first, from 0. A list comes first as a TABLE row with its count in
   * v.u, a record as one with 1; a field that is missing has no row, and nil no row at all. The
   * count of a list of values and its first item have the same key, entry and index: tell them
   * apart by the kind of the row, not by its key. A query that gives one value is one row with
   * entry 0. `out_rows` is how many rows the answer has: with more than `max_rows`, ask again with
   * room for them. Texts are valid until the next query.
   * An action is asked as the backend's own (a community document sends its command instead): 1
   * when the game was asked; 0 and the reason, or 0 and NONE when it failed (last_error).
   * Arguments: BOOL, INT, F64, STR, TEXTKEY or ASSET. */
  int (*query)(void* user, dwe_ui_key query, const dwe_ui_value* args, uint32_t nargs,
               dwe_ui_field* rows, uint32_t max_rows, uint32_t* out_rows);
  int (*action)(void* user, dwe_ui_key action, const dwe_ui_value* args, uint32_t nargs,
                dwe_ui_value* reason);
  /* A UI sound (DWE_UI_CUE_*). */
  void (*cue)(void* user, uint32_t cue);
  /* ABI 1.3: the id of a TEXTKEY or an ASSET (`kind`) and back; ids last as long as the host. 0 and
   * NULL when there is none. */
  uint32_t (*id_of)(void* user, uint32_t kind, const char* text, uint32_t length);
  const char* (*id_text)(void* user, uint32_t kind, uint32_t id, uint32_t* length);
} dwe_ui_host_contract;

/* Where a file of the packs comes from. */
typedef struct dwe_ui_file_source {
  const char* pack;
  uint32_t pack_length;
  const char* file;
  uint32_t file_length;
  const char* file_name;
  uint32_t file_name_length;
  const char* extension;
  uint32_t extension_length;
} dwe_ui_file_source;
enum { DWE_UI_CODE_SCRIPT = 0, DWE_UI_CODE_DOCUMENT = 1 };
typedef struct dwe_ui_host_files {
  uint32_t size;
  /* The bytes of an asset id; the host owns them until release. */
  int (*read)(void* user, const char* id, uint32_t length, const uint8_t** data, uint64_t* bytes);
  void (*release)(void* user, const uint8_t* data);
  /* 1 and the file's source when a pack has the id. */
  int (*find)(void* user, const char* id, uint32_t length, dwe_ui_file_source* source);
  /* Every id that starts with the prefix, one call of `each` per id. */
  void (*list)(void* user, const char* prefix, uint32_t length,
               void (*each)(void* each_user, const char* id, uint32_t id_length), void* each_user);
  /* 1 when the script, or the document with inline code, may run as the engine (DWE_UI_CODE_*). */
  int (*check_engine_code)(void* user, uint32_t kind, const char* id, uint32_t length);
  /* An image reference decoded as the UI draws it (palette, replacement, smoothing), until
   * image_release. */
  int (*image_load)(void* user, const char* reference, uint32_t length, dwe_ui_image* image);
  void (*image_release)(void* user, const dwe_ui_image* image);
  int (*image_size)(void* user, const char* reference, uint32_t length, uint32_t* width,
                    uint32_t* height);
} dwe_ui_host_files;

/* A placeholder of a text and its value: {name} becomes value. */
typedef struct dwe_ui_text_argument {
  const char* name;
  uint32_t name_length;
  const char* value;
  uint32_t value_length;
} dwe_ui_text_argument;
/* The calls that write into the caller's buffer return the bytes the whole text takes; the buffer
 * holds it when that is not more than its capacity. */
typedef struct dwe_ui_host_text {
  uint32_t size;
  uint32_t (*text)(void* user, const char* key, uint32_t length,
                   const dwe_ui_text_argument* arguments, uint32_t count, char* out,
                   uint32_t capacity);
  const char* (*language)(void* user, uint32_t* length);
  uint32_t (*language_count)(void* user);
  const char* (*language_name)(void* user, uint32_t index, uint32_t* length);
  uint32_t (*language_in_use)(void* user, char* out, uint32_t capacity);
  uint32_t (*upper_case)(void* user, const char* text, uint32_t length, const char* language,
                         uint32_t language_length, char* out, uint32_t capacity);
  uint32_t (*lower_case)(void* user, const char* text, uint32_t length, const char* language,
                         uint32_t language_length, char* out, uint32_t capacity);
  uint32_t (*number_text)(void* user, double value, char* out, uint32_t capacity);
} dwe_ui_host_text;

/* The glyph of a button prompt, its texts borrowed from the host until its next call. */
typedef struct dwe_ui_prompt_glyph {
  uint32_t kind;
  uint32_t face;
  uint32_t touch;
  const char* control;
  uint32_t control_length;
  const char* label;
  uint32_t label_length;
  const char* position;
  uint32_t position_length;
  const char* shape;
  uint32_t shape_length;
  const char* symbol;
  uint32_t symbol_length;
} dwe_ui_prompt_glyph;
/* The player's input as of the last tick; actions by their ids. */
typedef struct dwe_ui_host_input {
  uint32_t size;
  int (*is_down)(void* user, const char* action, uint32_t length);
  int (*was_pressed)(void* user, const char* action, uint32_t length);
  uint32_t (*device)(void* user); /* DWE_UI_DEVICE_* */
  const char* (*gamepad_family)(void* user, uint32_t* length);
  uint32_t (*prompt_label)(void* user, const char* action, uint32_t length, char* out,
                           uint32_t capacity);
  void (*prompt_glyph)(void* user, const char* action, uint32_t length, dwe_ui_prompt_glyph* glyph);
  /* ABI 1.7: grows when the player changes the controls; the prompts are asked for again. */
  uint32_t (*controls_revision)(void* user);
} dwe_ui_host_input;

typedef struct dwe_ui_borrowed_texture {
  dwe_ui_tex texture;
  uint32_t width, height;
} dwe_ui_borrowed_texture;
typedef struct dwe_ui_host_gfx {
  uint32_t size;
  /* A texture of premultiplied RGBA texels; 0 when it cannot be made. */
  dwe_ui_tex (*texture_create)(void* user, uint32_t width, uint32_t height, const uint8_t* rgba);
  /* Destroys a texture the backend made; a borrowed one stays the game's. */
  void (*texture_destroy)(void* user, dwe_ui_tex texture);
  /* 1 when the game lends a texture under a runtime/ name (texture 0 once it is gone). */
  int (*texture_named)(void* user, const char* name, uint32_t length,
                       dwe_ui_borrowed_texture* borrowed);
  /* Triangles; 0 when they cannot be made. A released geometry stays until the draw list that
   * may still name it is replaced. */
  dwe_ui_geom (*geometry_create)(void* user, const dwe_ui_vertex* vertices, uint32_t vertex_count,
                                 const int32_t* indices, uint32_t index_count);
  void (*geometry_release)(void* user, dwe_ui_geom geometry);
  /* Grows straight RGBA pixels by doublings with the field's upscaler into `out`, which holds
   * (width << doublings) * (height << doublings) pixels. Safe on any thread. */
  int (*smooth)(void* user, uint32_t width, uint32_t height, const uint8_t* rgba,
                uint32_t doublings, uint8_t* out);
  /* The skin's cursor and its click point; NULL shows the system's arrow (DWE_UI_CAP_CURSOR). */
  void (*cursor)(void* user, const dwe_ui_image* image, uint32_t hot_x, uint32_t hot_y);
  /* ABI 1.4: texture_create with mip maps, for a picture drawn far under its own size. */
  dwe_ui_tex (*texture_create_mipmapped)(void* user, uint32_t width, uint32_t height,
                                         const uint8_t* rgba);
} dwe_ui_host_gfx;

/* The whole host. Tables a host lacks are NULL; the host outlives the backend. */
typedef struct dwe_ui_host {
  uint32_t size;
  uint32_t abi; /* DWE_UI_ABI of the host's header */
  dwe_ui_caps caps;
  void* user;
  const dwe_ui_contract* contract;
  const dwe_ui_host_log* log;
  const dwe_ui_host_contract* game;
  const dwe_ui_host_files* files; /* DWE_UI_CAP_FILES */
  const dwe_ui_host_text* text;
  const dwe_ui_host_input* input;
  const dwe_ui_host_gfx* gfx; /* DWE_UI_CAP_GPU_DRAW */
  double (*now_seconds)(void* user);
  /* The message of the last host call that failed. */
  const char* (*last_error)(void* user, uint32_t* length);
} dwe_ui_host;

#ifdef __cplusplus
}
#endif

#endif /* DWE_UI_HOST_H */
