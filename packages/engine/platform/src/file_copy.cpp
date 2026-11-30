#include <dwe/core/message.hpp>
#include <dwe/platform/file_copy.hpp>

#include <SDL3/SDL.h>

#include <cstddef>
#include <fstream>
#include <memory>
#include <string>
#include <system_error>
#include <vector>

#include "messages.hpp"

namespace dwe::platform {
namespace {

constexpr std::size_t CopyBufferSize = std::size_t{1} << 20;

struct IoStreamCloser {
  void operator()(SDL_IOStream* stream) const { SDL_CloseIO(stream); }
};
using IoStream = std::unique_ptr<SDL_IOStream, IoStreamCloser>;

} // namespace

core::Result<void> copyToFile(std::string_view source, const std::filesystem::path& target) {
  const IoStream in{SDL_IOFromFile(std::string{source}.c_str(), "rb")};
  if (!in) {
    return core::fail(core::formatMessage(messages::CannotOpenFile, source, SDL_GetError()));
  }
  std::error_code error;
  std::filesystem::create_directories(target.parent_path(), error);
  std::ofstream out{target, std::ios::binary | std::ios::trunc};
  if (!out) {
    return core::fail(core::formatMessage(messages::CannotWriteFile, target.string()));
  }
  std::vector<char> buffer(CopyBufferSize);
  for (;;) {
    const std::size_t read = SDL_ReadIO(in.get(), buffer.data(), buffer.size());
    if (read == 0) {
      break;
    }
    out.write(buffer.data(), static_cast<std::streamsize>(read));
  }
  out.flush();
  if (SDL_GetIOStatus(in.get()) != SDL_IO_STATUS_EOF || !out) {
    return core::fail(core::formatMessage(messages::CannotCopyFile, source, target.string()));
  }
  return {};
}

} // namespace dwe::platform
