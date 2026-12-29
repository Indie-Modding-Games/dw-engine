#include "loop/BlackBox.hpp"

#include <CoreLog.hpp>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <format>
#include <utility>

#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif

namespace dwe::app {

namespace {

constexpr double SecondsBetweenLines = 5.0;

struct Closer {
  void operator()(std::FILE* file) const { std::fclose(file); }
};
using File = std::unique_ptr<std::FILE, Closer>;

File create(const std::filesystem::path& path) {
#ifdef _WIN32
  return File{_wfopen(path.c_str(), L"wb")};
#else
  return File{std::fopen(path.c_str(), "wb")};
#endif
}

void toDisk(std::FILE* file) {
  std::fflush(file);
#ifdef _WIN32
  _commit(_fileno(file));
#else
  fsync(fileno(file));
#endif
}

} // namespace

BlackBox::BlackBox(std::filesystem::path path)
    : path_{std::move(path)}, worker_{[this](const std::stop_token& stop) { work(stop); }} {}

BlackBox::~BlackBox() = default;

std::unique_ptr<BlackBox> BlackBox::asked() {
  // NOLINTNEXTLINE(concurrency-mt-unsafe): read once at start; nothing sets it.
  const char* path = std::getenv(BlackBoxVariable.data());
  if (path == nullptr || *path == '\0') {
    return nullptr;
  }
  return std::make_unique<BlackBox>(path);
}

bool BlackBox::due(double now) {
  if (now < next_) {
    return false;
  }
  next_ = now + SecondsBetweenLines;
  return true;
}

void BlackBox::note(std::string line) {
  const auto now = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
  {
    const std::scoped_lock lock{mutex_};
    pending_ += std::format("{:%H:%M:%S} {}\n", now, line);
  }
  wake_.notify_one();
}

void BlackBox::work(const std::stop_token& stop) {
  const File file = create(path_);
  if (!file) {
    core::logWarning("game: the black box can't be written");
    return;
  }
  while (true) {
    std::string lines;
    {
      std::unique_lock lock{mutex_};
      wake_.wait(lock, stop, [this] { return !pending_.empty(); });
      lines = std::exchange(pending_, {});
    }
    if (lines.empty()) {
      return;
    }
    std::fwrite(lines.data(), 1, lines.size(), file.get());
    toDisk(file.get());
  }
}

} // namespace dwe::app
