#include "file_log.hpp"

#include <dwe/core/log.hpp>

#include <chrono>
#include <fstream>
#include <memory>
#include <mutex>
#include <system_error>
#include <utility>

namespace dwe::app {

namespace {

// The sink outlives the screen that started it: the log is written until the process ends.
struct LogFile {
  std::mutex mutex;
  std::ofstream stream;
  std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
};

} // namespace

void startLogFile(const std::filesystem::path& folder) {
  static bool started = false;
  if (std::exchange(started, true)) {
    return;
  }
  std::error_code error;
  std::filesystem::create_directories(folder, error);
  const std::filesystem::path current = folder / LogFileName;
  if (std::filesystem::exists(current, error)) {
    std::filesystem::rename(current, folder / PreviousLogFileName, error);
  }
  auto file = std::make_shared<LogFile>();
  file->stream.open(current, std::ios::binary | std::ios::trunc);
  if (!file->stream) {
    return;
  }
  core::addLogSink([file](core::LogLevel level, std::string_view message) {
    const std::scoped_lock lock{file->mutex};
    const auto seconds =
        std::chrono::duration<double>(std::chrono::steady_clock::now() - file->start);
    file->stream << '[' << static_cast<long long>(seconds.count()) << "s] ["
                 << core::logLevelName(level) << "] " << message << '\n';
    file->stream.flush();
  });
}

std::string readLogTail(const std::filesystem::path& file, std::size_t maxBytes) {
  std::ifstream stream{file, std::ios::binary | std::ios::ate};
  if (!stream) {
    return {};
  }
  const auto size = static_cast<std::size_t>(stream.tellg());
  const std::size_t from = size > maxBytes ? size - maxBytes : 0;
  stream.seekg(static_cast<std::streamoff>(from));
  std::string text(size - from, '\0');
  stream.read(text.data(), static_cast<std::streamsize>(text.size()));
  text.resize(static_cast<std::size_t>(stream.gcount()));
  if (from > 0) {
    // Cut mid-line: drop the part line.
    if (const auto newline = text.find('\n'); newline != std::string::npos) {
      text.erase(0, newline + 1);
    }
  }
  return text;
}

} // namespace dwe::app
