#include "ambience/ClipLoader.hpp"

#include <AssetId.hpp>
#include <AssetsSound.hpp>
#include <CoreLog.hpp>

#include <cstddef>
#include <expected>
#include <span>
#include <utility>

namespace dwe::app {

namespace {

using game::ambience::ClipState;

// How long a clip nobody asks for stays: a walk back and forth over the edge of a sound does not
// read it again each time.
constexpr double KeptSeconds = 6.0;
constexpr std::size_t PieceBytes = std::size_t{64} * 1024;

core::Result<std::vector<std::byte>> readWhole(assets::FileReader& reader) {
  std::vector<std::byte> bytes;
  while (true) {
    const std::size_t start = bytes.size();
    bytes.resize(start + PieceBytes);
    const auto read = reader.read(std::span{bytes}.subspan(start));
    if (!read) {
      return std::unexpected{read.error()};
    }
    bytes.resize(start + *read);
    if (*read < PieceBytes) {
      return bytes;
    }
  }
}

core::Result<std::shared_ptr<const audio::Clip>> decodeClip(assets::FileReader& reader,
                                                            std::string_view extension) {
  auto bytes = readWhole(reader);
  if (!bytes) {
    return std::unexpected{bytes.error()};
  }
  auto sound = extension == ".wav" ? assets::decodeWav(*bytes) : assets::decodeOpus(*bytes);
  if (!sound) {
    return std::unexpected{sound.error()};
  }
  auto clip = std::make_shared<audio::Clip>(audio::Clip{.sampleRate = sound->sampleRate,
                                                        .channels = sound->channels,
                                                        .pcm = std::move(sound->pcm),
                                                        .loop = std::nullopt});
  if (sound->loop) {
    clip->loop = audio::ClipLoop{.start = sound->loop->start, .length = sound->loop->length};
  }
  if (auto playable = audio::checkClip(*clip); !playable) {
    return std::unexpected{playable.error()};
  }
  return clip;
}

} // namespace

ClipLoader::~ClipLoader() {
  worker_.request_stop();
  shared_.wake.notify_all();
}

ClipState ClipLoader::state(const std::string& file) {
  const auto known = entries_.find(file);
  if (known != entries_.end()) {
    known->second.unused = 0.0;
    return known->second.state;
  }
  Entry& entry = entries_[file];
  const auto id = assets::AssetId::parse(file);
  const assets::AssetSource* source = id ? files_->resolve(*id) : nullptr;
  auto reader =
      source != nullptr
          ? files_->open(*id)
          : core::Result<std::unique_ptr<assets::FileReader>>{core::fail("no pack has it")};
  if (!reader) {
    core::logWarning("ambience: {}: {}", file, reader.error().message);
    entry.state = ClipState::Missing;
    return entry.state;
  }
  {
    const std::scoped_lock lock{shared_.mutex};
    shared_.jobs.push_back({.file = file,
                            .extension = source->file.extension().string(),
                            .reader = std::move(*reader)});
  }
  if (!worker_.joinable()) {
    worker_ = std::jthread{[this](const std::stop_token& stop) { work(stop); }};
  }
  shared_.wake.notify_one();
  return entry.state;
}

std::shared_ptr<const audio::Clip> ClipLoader::clip(const std::string& file) const {
  const auto known = entries_.find(file);
  return known != entries_.end() ? known->second.clip : nullptr;
}

void ClipLoader::update(double seconds) {
  std::vector<Done> done;
  {
    const std::scoped_lock lock{shared_.mutex};
    done.swap(shared_.done);
  }
  for (Done& finished : done) {
    const auto entry = entries_.find(finished.file);
    if (entry == entries_.end()) {
      continue;
    }
    if (finished.clip) {
      entry->second.state = ClipState::Ready;
      entry->second.clip = std::move(*finished.clip);
    } else {
      entry->second.state = ClipState::Missing;
      core::logWarning("ambience: {}: {}", finished.file, finished.clip.error().message);
    }
  }
  for (auto& [file, entry] : entries_) {
    entry.unused += seconds;
  }
  // A Missing one stays, so its warning comes once.
  std::erase_if(entries_, [](const auto& item) {
    return item.second.state == ClipState::Ready && item.second.unused > KeptSeconds;
  });
}

void ClipLoader::clear() {
  entries_.clear();
  const std::scoped_lock lock{shared_.mutex};
  shared_.jobs.clear();
  shared_.done.clear();
}

void ClipLoader::work(const std::stop_token& stop) {
  std::unique_lock lock{shared_.mutex};
  while (shared_.wake.wait(lock, stop, [this] { return !shared_.jobs.empty(); })) {
    Job job = std::move(shared_.jobs.front());
    shared_.jobs.erase(shared_.jobs.begin());
    lock.unlock();
    Done done{.file = std::move(job.file), .clip = decodeClip(*job.reader, job.extension)};
    lock.lock();
    shared_.done.push_back(std::move(done));
  }
}

} // namespace dwe::app
