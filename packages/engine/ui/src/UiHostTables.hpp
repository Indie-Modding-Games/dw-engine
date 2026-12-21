#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace dwe::ui {

// The host's side of the backend boundary as tables of plain function pointers, shaped like the
// host tables of dwe_ui_backend.h (apps/docs/architecture/modules.md#host-tables): every call takes
// the host's `user` first and only plain values; strings are (pointer, length) UTF-8 slices valid
// during the call, and what the host hands back is borrowed until its next call of that table
// unless a release says otherwise. A call that fails returns 0 and leaves its message in
// HostTables::last_error.

enum : std::uint32_t {
  HostLogDebug = 0,
  HostLogInfo = 1,
  HostLogWarning = 2,
  HostLogError = 3,
};

struct HostLogTable {
  std::uint32_t size;
  void (*write)(void* user, std::uint32_t level, const char* message, std::uint32_t length);
};

// Where a file of the packs comes from: the pack whose file won, its path in that pack, its file
// name and its extension.
struct HostFileSource {
  const char* pack;
  std::uint32_t pack_length;
  const char* file;
  std::uint32_t file_length;
  const char* file_name;
  std::uint32_t file_name_length;
  const char* extension;
  std::uint32_t extension_length;
};

// An RGBA image (straight alpha) and the size it takes when drawn.
struct HostImage {
  std::uint32_t width;
  std::uint32_t height;
  const std::uint8_t* rgba;
  std::uint32_t drawn_width;
  std::uint32_t drawn_height;
};

enum : std::uint32_t { HostCodeScript = 0, HostCodeDocument = 1 };

struct HostFilesTable {
  std::uint32_t size;
  // The bytes of an asset id; the host owns them until release.
  int (*read)(void* user, const char* id, std::uint32_t length, const std::uint8_t** data,
              std::uint64_t* bytes);
  void (*release)(void* user, const std::uint8_t* data);
  // 1 and the file's source when a pack has the id, else 0.
  int (*find)(void* user, const char* id, std::uint32_t length, HostFileSource* source);
  // Every id that starts with the prefix, one call of `each` per id.
  void (*list)(void* user, const char* prefix, std::uint32_t length,
               void (*each)(void* each_user, const char* id, std::uint32_t id_length),
               void* each_user);
  // 1 when the script, or the document with inline code, may run as the engine (HostCode*).
  int (*check_engine_code)(void* user, std::uint32_t kind, const char* id, std::uint32_t length);
  // An image reference (UiImageReference.hpp text) decoded as the UI draws it, until image_release.
  int (*image_load)(void* user, const char* reference, std::uint32_t length, HostImage* image);
  void (*image_release)(void* user, const HostImage* image);
  int (*image_size)(void* user, const char* reference, std::uint32_t length, std::uint32_t* width,
                    std::uint32_t* height);
};

// A placeholder of a text and its value: {name} becomes value.
struct HostTextArgument {
  const char* name;
  std::uint32_t name_length;
  const char* value;
  std::uint32_t value_length;
};

// The calls that write text into the caller's buffer return the bytes the whole text takes; the
// buffer holds it when that is not more than its capacity.
struct HostTextTable {
  std::uint32_t size;
  std::uint32_t (*text)(void* user, const char* key, std::uint32_t length,
                        const HostTextArgument* arguments, std::uint32_t count, char* out,
                        std::uint32_t capacity);
  const char* (*language)(void* user, std::uint32_t* length);
  std::uint32_t (*language_count)(void* user);
  const char* (*language_name)(void* user, std::uint32_t index, std::uint32_t* length);
  std::uint32_t (*language_in_use)(void* user, char* out, std::uint32_t capacity);
  std::uint32_t (*upper_case)(void* user, const char* text, std::uint32_t length,
                              const char* language, std::uint32_t language_length, char* out,
                              std::uint32_t capacity);
  std::uint32_t (*lower_case)(void* user, const char* text, std::uint32_t length,
                              const char* language, std::uint32_t language_length, char* out,
                              std::uint32_t capacity);
  std::uint32_t (*number_text)(void* user, double value, char* out, std::uint32_t capacity);
};

enum : std::uint32_t { HostDeviceKeyboardMouse = 0, HostDeviceGamepad = 1 };

// The glyph of a button prompt (UiPromptGlyph.hpp) with its texts borrowed from the host.
struct HostPromptGlyph {
  std::uint32_t kind;
  std::uint32_t face;
  std::uint32_t touch;
  const char* control;
  std::uint32_t control_length;
  const char* label;
  std::uint32_t label_length;
  const char* position;
  std::uint32_t position_length;
  const char* shape;
  std::uint32_t shape_length;
  const char* symbol;
  std::uint32_t symbol_length;
};

// The player's input as of the last tick the app gave the UI; actions by their input/actions.yaml
// ids.
struct HostInputTable {
  std::uint32_t size;
  int (*is_down)(void* user, const char* action, std::uint32_t length);
  int (*was_pressed)(void* user, const char* action, std::uint32_t length);
  // HostDevice*, and for a gamepad its family id ("xbox", "generic").
  std::uint32_t (*device)(void* user);
  const char* (*gamepad_family)(void* user, std::uint32_t* length);
  std::uint32_t (*prompt_label)(void* user, const char* action, std::uint32_t length, char* out,
                                std::uint32_t capacity);
  void (*prompt_glyph)(void* user, const char* action, std::uint32_t length,
                       HostPromptGlyph* glyph);
};

// A texture or a geometry of the host; 0 is none.
using HostTexture = std::uint32_t;
using HostGeometry = std::uint32_t;

// A vertex of the UI's triangles: pixels, a premultiplied colour and texture coordinates.
struct UiVertex {
  std::array<float, 2> position;
  std::array<std::uint8_t, 4> colour;
  std::array<float, 2> texCoord;
};

struct HostBorrowedTexture {
  HostTexture texture;
  std::uint32_t width;
  std::uint32_t height;
};

struct HostGfxTable {
  std::uint32_t size;
  // A texture of premultiplied RGBA texels; 0 when it cannot be made.
  HostTexture (*texture_create)(void* user, std::uint32_t width, std::uint32_t height,
                                const std::uint8_t* rgba);
  // Destroys a texture the backend made; a borrowed one stays the game's.
  void (*texture_destroy)(void* user, HostTexture texture);
  // 1 when the game lends a texture under a runtime/ name (texture 0 once it is gone), else 0.
  int (*texture_named)(void* user, const char* name, std::uint32_t length,
                       HostBorrowedTexture* borrowed);
  // Triangles of UiVertex; 0 when they cannot be made. The host keeps a released geometry until
  // the draw list that may still name it is replaced.
  HostGeometry (*geometry_create)(void* user, const UiVertex* vertices, std::uint32_t vertex_count,
                                  const std::int32_t* indices, std::uint32_t index_count);
  void (*geometry_release)(void* user, HostGeometry geometry);
  // Grows straight RGBA pixels by doublings with the field's upscaler into `out`, which holds
  // (width << doublings) * (height << doublings) pixels. Safe on any thread.
  int (*smooth)(void* user, std::uint32_t width, std::uint32_t height, const std::uint8_t* rgba,
                std::uint32_t doublings, std::uint8_t* out);
  // The skin's mouse cursor with its click point; none (nullptr) shows the system's arrow.
  void (*cursor)(void* user, const HostImage* image, std::uint32_t hot_x, std::uint32_t hot_y);
};

enum : std::uint64_t {
  // The host draws: textures and geometry are made and the draw list is replayed.
  HostCapGpuDraw = 1U << 7U,
  // The host shows the cursor a skin picks.
  HostCapCursor = 1U << 23U,
};

// The version of these tables: major in the high 16 bits, minor in the low ones.
inline constexpr std::uint32_t HostTablesAbi = 1U << 16U;

// The whole host the backend starts with. The host outlives the backend.
struct HostTables {
  std::uint32_t size;
  std::uint32_t abi;
  std::uint64_t caps;
  void* user;
  const HostLogTable* log;
  const HostFilesTable* files;
  const HostTextTable* text;
  const HostInputTable* input;
  const HostGfxTable* gfx;
  // Seconds from a monotonic clock.
  double (*now_seconds)(void* user);
  // The message of the last call that failed.
  const char* (*last_error)(void* user, std::uint32_t* length);
};

} // namespace dwe::ui
