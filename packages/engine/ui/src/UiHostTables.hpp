#pragma once

#include <dwe_ui_backend.h>

#include <cstdint>

namespace dwe::ui {

// The host's side of the backend boundary: the host tables of dwe_ui_backend.h
// (apps/docs/architecture/modules.md#host-tables) under the names ui and its backend use. Every
// call takes the host's `user` first and only plain values; strings are (pointer, length) UTF-8
// slices valid during the call, and what the host hands back is borrowed until its next call of
// that table unless a release says otherwise. A call that fails returns 0 and leaves its message in
// HostTables::last_error.
using HostLogTable = dwe_ui_host_log;
using HostFileSource = dwe_ui_file_source;
using HostImage = dwe_ui_image;
using HostFilesTable = dwe_ui_host_files;
using HostTextArgument = dwe_ui_text_argument;
using HostTextTable = dwe_ui_host_text;
using HostPromptGlyph = dwe_ui_prompt_glyph;
using HostInputTable = dwe_ui_host_input;
using HostTexture = dwe_ui_tex;
using HostGeometry = dwe_ui_geom;
using UiVertex = dwe_ui_vertex;
using HostBorrowedTexture = dwe_ui_borrowed_texture;
using HostGfxTable = dwe_ui_host_gfx;
using HostContractTable = dwe_ui_host_contract;
using HostTables = dwe_ui_host;

inline constexpr std::uint32_t HostLogDebug = DWE_UI_LOG_DEBUG;
inline constexpr std::uint32_t HostLogInfo = DWE_UI_LOG_INFO;
inline constexpr std::uint32_t HostLogWarning = DWE_UI_LOG_WARNING;
inline constexpr std::uint32_t HostLogError = DWE_UI_LOG_ERROR;
inline constexpr std::uint32_t HostCodeScript = DWE_UI_CODE_SCRIPT;
inline constexpr std::uint32_t HostCodeDocument = DWE_UI_CODE_DOCUMENT;
inline constexpr std::uint32_t HostDeviceKeyboardMouse = DWE_UI_DEVICE_KEYBOARD_MOUSE;
inline constexpr std::uint32_t HostDeviceGamepad = DWE_UI_DEVICE_GAMEPAD;
// What dwe always gives a backend.
inline constexpr std::uint64_t HostCapsAlways = DWE_UI_CAP_HEAP | DWE_UI_CAP_FLOAT |
                                                DWE_UI_CAP_STRINGS | DWE_UI_CAP_FILES |
                                                DWE_UI_CAP_IMAGE_SMOOTH | DWE_UI_CAP_TYPED_VALUES;
// The host draws: textures and geometry are made and the draw list is replayed.
inline constexpr std::uint64_t HostCapGpuDraw = DWE_UI_CAP_GPU_DRAW;
// The host shows the cursor a skin picks.
inline constexpr std::uint64_t HostCapCursor = DWE_UI_CAP_CURSOR;
// The version of these tables: major in the high 16 bits, minor in the low ones.
inline constexpr std::uint32_t HostTablesAbi =
    (std::uint32_t{DWE_UI_ABI_MAJOR} << 16U) | std::uint32_t{DWE_UI_ABI_MINOR};

} // namespace dwe::ui
