#include <CoreLog.hpp>
#include <LocalizationTextCase.hpp>

#include <algorithm>
#include <array>
#include <cstring>
#include <string_view>

#include "host/HostBindings.hpp"

namespace dwe::ui {
namespace {

// Writes a text into the caller's buffer when it fits; the bytes it takes either way.
std::uint32_t written(std::string_view text, char* out, std::uint32_t capacity) {
  if (text.size() <= capacity && !text.empty()) {
    std::memcpy(out, text.data(), text.size());
  }
  return hostLength(text);
}

int failed(HostState& state, const Error& error) {
  state.error = error.message;
  return 0;
}

const char* lent(std::string_view text, std::uint32_t* length) {
  *length = hostLength(text);
  return text.data();
}

void writeLog(void* /*user*/, std::uint32_t level, const char* message, std::uint32_t length) {
  constexpr std::array Levels{core::LogLevel::Debug, core::LogLevel::Info, core::LogLevel::Warning,
                              core::LogLevel::Error};
  core::writeLog(Levels.at(std::min<std::size_t>(level, Levels.size() - 1)),
                 hostView(message, length));
}

constexpr HostLogTable LogTable{.size = sizeof(HostLogTable), .write = writeLog};

int readFile(void* user, const char* id, std::uint32_t length, const std::uint8_t** data,
             std::uint64_t* bytes) {
  HostState& state = hostState(user);
  auto read = state.files.read(hostView(id, length));
  if (!read) {
    return failed(state, read.error());
  }
  // An empty file still lends a pointer of its own, so its release finds it.
  read->reserve(1);
  *data = reinterpret_cast<const std::uint8_t*>(read->data());
  *bytes = read->size();
  state.reads.insert_or_assign(*data, std::move(*read));
  return 1;
}

void releaseFile(void* user, const std::uint8_t* data) {
  hostState(user).reads.erase(data);
}

int findFile(void* user, const char* id, std::uint32_t length, HostFileSource* source) {
  HostState& state = hostState(user);
  std::optional<FileSource> found = state.files.find(hostView(id, length));
  if (!found) {
    return 0;
  }
  state.source = std::move(*found);
  const FileSource& kept = state.source;
  *source = {.pack = kept.pack.data(),
             .pack_length = hostLength(kept.pack),
             .file = kept.file.data(),
             .file_length = hostLength(kept.file),
             .file_name = kept.fileName.data(),
             .file_name_length = hostLength(kept.fileName),
             .extension = kept.extension.data(),
             .extension_length = hostLength(kept.extension)};
  return 1;
}

void listFiles(void* user, const char* prefix, std::uint32_t length,
               void (*each)(void* each_user, const char* id, std::uint32_t id_length),
               void* each_user) {
  const std::string_view start = hostView(prefix, length);
  for (const AssetId& id : hostState(user).files.files().ids()) {
    if (id.str().starts_with(start)) {
      each(each_user, id.str().data(), hostLength(id.str()));
    }
  }
}

int checkEngineCode(void* user, std::uint32_t kind, const char* id, std::uint32_t length) {
  HostState& state = hostState(user);
  if (auto trusted = state.files.checkEngineCode(kind, hostView(id, length)); !trusted) {
    return failed(state, trusted.error());
  }
  return 1;
}

int loadImage(void* user, const char* reference, std::uint32_t length, HostImage* image) {
  HostState& state = hostState(user);
  auto loaded = state.files.loadImage(hostView(reference, length));
  if (!loaded) {
    return failed(state, loaded.error());
  }
  loaded->pixels.pixels.reserve(1);
  const auto* rgba = reinterpret_cast<const std::uint8_t*>(loaded->pixels.pixels.data());
  *image = {.size = sizeof(HostImage),
            .width = loaded->pixels.width,
            .height = loaded->pixels.height,
            .rgba = rgba,
            .drawn_width = loaded->size.width,
            .drawn_height = loaded->size.height};
  state.images.insert_or_assign(rgba, std::move(*loaded));
  return 1;
}

void releaseImage(void* user, const HostImage* image) {
  hostState(user).images.erase(image->rgba);
}

int imageSize(void* user, const char* reference, std::uint32_t length, std::uint32_t* width,
              std::uint32_t* height) {
  HostState& state = hostState(user);
  auto size = state.files.imageSize(hostView(reference, length));
  if (!size) {
    return failed(state, size.error());
  }
  *width = size->width;
  *height = size->height;
  return 1;
}

constexpr HostFilesTable FilesTable{.size = sizeof(HostFilesTable),
                                    .read = readFile,
                                    .release = releaseFile,
                                    .find = findFile,
                                    .list = listFiles,
                                    .check_engine_code = checkEngineCode,
                                    .image_load = loadImage,
                                    .image_release = releaseImage,
                                    .image_size = imageSize};

} // namespace

const HostLogTable& hostLogTable() {
  return LogTable;
}

const HostFilesTable& hostFilesTable() {
  return FilesTable;
}

int hostFailed(HostState& state, const Error& error) {
  return failed(state, error);
}

std::uint32_t hostWritten(std::string_view text, char* out, std::uint32_t capacity) {
  return written(text, out, capacity);
}

const char* hostLent(std::string_view text, std::uint32_t* length) {
  return lent(text, length);
}

} // namespace dwe::ui
