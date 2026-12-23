#include "world_map/WorldMapArt.hpp"

#include <AssetId.hpp>
#include <AssetsImage.hpp>
#include <CoreLog.hpp>
#include <PackedTexture.hpp>

#include <algorithm>
#include <array>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <mutex>
#include <thread>
#include <utility>

namespace dwe::app {

namespace {

// Frames a picture stays after it was last drawn, so a drag back finds it.
constexpr std::uint64_t KeptFrames = 180;
// The first bytes of a KTX2 file.
constexpr std::array KtxStart{std::byte{0xAB}, std::byte{'K'}, std::byte{'T'}, std::byte{'X'}};

core::Result<assets::TextureData> decode(std::span<const std::byte> bytes, bool bc7) {
  if (bytes.size() > KtxStart.size() &&
      std::ranges::equal(bytes.first(KtxStart.size()), KtxStart)) {
    return assets::decodeKtx2(bytes,
                              bc7 ? assets::TexelEncoding::Bc7 : assets::TexelEncoding::Rgba8);
  }
  auto image = assets::decodePng(bytes);
  if (!image) {
    return std::unexpected{image.error()};
  }
  assets::TextureData data{.width = image->width, .height = image->height, .levels = {}};
  data.levels.push_back(std::move(image->pixels));
  return data;
}

void drop(render::Renderer& renderer, std::optional<rhi::TextureId>& texture) {
  if (texture) {
    renderer.destroyTexture(*texture);
    texture.reset();
  }
}

} // namespace

// Reads and decodes the pictures asked for, in order, on a thread of its own.
class WorldMapArt::Reader {
public:
  struct Done {
    std::string image;
    core::Result<assets::TextureData> data;
  };

  Reader(const assets::VirtualFileSystem& files, bool bc7)
      : files_{&files}, bc7_{bc7}, thread_{[this](const std::stop_token& stop) { run(stop); }} {}

  void ask(assets::AssetId image) {
    {
      const std::scoped_lock lock{mutex_};
      asked_.push_back(std::move(image));
    }
    wake_.notify_one();
  }

  std::optional<Done> take() {
    const std::scoped_lock lock{mutex_};
    if (done_.empty()) {
      return std::nullopt;
    }
    Done first = std::move(done_.front());
    done_.pop_front();
    return first;
  }

private:
  void run(const std::stop_token& stop) {
    std::unique_lock lock{mutex_};
    while (wake_.wait(lock, stop, [this] { return !asked_.empty(); })) {
      const assets::AssetId image = std::move(asked_.front());
      asked_.pop_front();
      lock.unlock();
      auto data = files_->read(image).and_then(
          [this](const std::vector<std::byte>& bytes) { return decode(bytes, bc7_); });
      lock.lock();
      done_.push_back({.image = image.str(), .data = std::move(data)});
    }
  }

  const assets::VirtualFileSystem* files_;
  bool bc7_;
  std::mutex mutex_;
  std::condition_variable_any wake_;
  std::deque<assets::AssetId> asked_;
  std::deque<Done> done_;
  std::jthread thread_;
};

WorldMapArt::WorldMapArt(render::Renderer& renderer, const assets::VirtualFileSystem& files)
    : renderer_{&renderer}, files_{&files},
      reader_{std::make_unique<Reader>(files, rhi::supportsBc7(renderer.device()))} {}

WorldMapArt::~WorldMapArt() {
  for (auto& [image, piece] : pieces_) {
    drop(*renderer_, piece.texture);
  }
}

WorldMapArt::Piece& WorldMapArt::ask(std::string_view image) {
  const auto [found, added] = pieces_.try_emplace(std::string{image});
  if (const auto id = assets::AssetId::parse(image);
      added && id && files_->resolve(*id) != nullptr) {
    reader_->ask(*id);
  }
  return found->second;
}

void WorldMapArt::keep(std::string_view image) {
  ask(image).kept = true;
}

std::optional<std::uint32_t> WorldMapArt::find(std::string_view image) {
  Piece& piece = ask(image);
  piece.drawn = frame_;
  return piece.texture ? std::optional{piece.texture->index} : std::nullopt;
}

void WorldMapArt::update() {
  ++frame_;
  if (auto done = reader_->take()) {
    const auto piece = pieces_.find(done->image);
    if (!done->data) {
      core::logWarning("world map: {}: {}", done->image, done->data.error().message);
    } else if (piece != pieces_.end() && !piece->second.texture) {
      put(piece->second, done->image, *done->data);
    }
  }
  std::erase_if(pieces_, [this](auto& entry) {
    Piece& piece = entry.second;
    const bool old = piece.texture && !piece.kept && frame_ - piece.drawn > KeptFrames;
    if (old) {
      drop(*renderer_, piece.texture);
    }
    return old;
  });
}

void WorldMapArt::letGo() {
  std::erase_if(pieces_, [this](auto& entry) {
    const bool gone = !entry.second.kept;
    if (gone) {
      drop(*renderer_, entry.second.texture);
    }
    return gone;
  });
}

void WorldMapArt::put(Piece& piece, std::string_view image, const assets::TextureData& data) {
  std::vector<std::span<const std::byte>> levels;
  for (const std::vector<std::byte>& level : data.levels) {
    levels.emplace_back(level);
  }
  const bool bc7 = data.encoding == assets::TexelEncoding::Bc7;
  auto texture = render::createPackedTexture(
      *renderer_, {.format = bc7 ? rhi::TextureFormat::Bc7Unorm : rhi::TextureFormat::Rgba8Unorm,
                   .width = data.width,
                   .height = data.height,
                   .levels = levels});
  if (!texture) {
    core::logWarning("world map: {}: {}", image, texture.error().message);
    return;
  }
  piece.texture = *texture;
  piece.drawn = frame_;
}

} // namespace dwe::app
