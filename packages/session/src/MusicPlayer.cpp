#include <AssetId.hpp>
#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <MusicPlayer.hpp>
#include <SessionMessages.hpp>

#include <format>
#include <string>
#include <string_view>
#include <utility>

namespace dwe::session {

namespace {

// sound.c: playMusic, the fonts on the disc.
constexpr std::int64_t FirstFont = 1;
constexpr std::int64_t LastFont = 0x21;
// sound.c: seqPlay, SsSeqSetVol(.., 0x50, 0x50) of a full 0x7F.
constexpr float SequenceVolume = 80.0F / 127.0F;

std::string folderOf(std::int64_t font) {
  return std::format("music/{:03}", font);
}

} // namespace

core::Result<std::vector<std::byte>> readMusicAsset(const assets::VirtualFileSystem& files,
                                                    const std::string& id) {
  auto parsed = assets::AssetId::parse(id);
  if (!parsed) {
    return std::unexpected{parsed.error()};
  }
  return files.read(*parsed);
}

bool MusicPlayer::release() {
  return std::exchange(held_, false);
}

bool MusicPlayer::playing(std::int64_t font, std::int64_t track) const {
  if (!loaded_ || loaded_->font != font || !currentTrack_) {
    return false;
  }
  if (track < 0 || loaded_->meta.track(static_cast<std::uint32_t>(track)) == nullptr) {
    track = 0;
  }
  return *currentTrack_ == track;
}

void MusicPlayer::stop() {
  core::logDebug("[port:audio] stopBGM (sound.c:779)");
  audio_->stopMusic();
  currentTrack_.reset();
}

void MusicPlayer::play(std::int64_t font, std::int64_t track) {
  if (held_) {
    core::logDebug("[port:audio] playMusic (sound.c:753): font={} track={} held by a movie", font,
                   track);
    return;
  }
  if (font < FirstFont || font > LastFont) {
    core::logDebug("[port:audio] playMusic (sound.c:753): font {} is not a music font", font);
    return;
  }
  if (loaded_ && loaded_->font == font && currentTrack_ == track) {
    return;
  }
  const LoadedFont* current = load(font);
  if (current == nullptr) {
    return;
  }
  // seqOpen: a song past the font's last plays its first one.
  const auto* song = track >= 0 ? current->meta.track(static_cast<std::uint32_t>(track)) : nullptr;
  if (song == nullptr) {
    track = 0;
    song = current->meta.track(0);
  }
  currentTrack_ = track;
  const std::string folder = folderOf(font);
  if (song == nullptr) {
    core::logWarning("{}", core::formatMessage(messages::MusicSongFailed, folder, track,
                                               "font_meta.yaml lists no songs"));
    return;
  }
  const std::string file = song->file.substr(0, song->file.rfind('.'));
  auto bytes = readMusicAsset(*files_, std::format("{}/{}", folder, file));
  if (!bytes) {
    core::logWarning(
        "{}", core::formatMessage(messages::MusicSongFailed, folder, track, bytes.error().message));
    return;
  }
  auto read = assets::readSong(*bytes);
  if (!read) {
    core::logWarning(
        "{}", core::formatMessage(messages::MusicSongFailed, folder, track, read.error().message));
    return;
  }
  core::logDebug("[port:audio] seqPlay (sound.c:488): font={} track={} {} events={}", font, track,
                 song->loops ? "forever" : "once", read->events.size());
  if (auto played =
          audio_->playMusic({.font = current->synth,
                             .song = std::make_shared<const assets::Song>(std::move(*read)),
                             .loops = song->loops,
                             .gain = SequenceVolume});
      !played) {
    core::logWarning("{}", core::formatMessage(messages::MusicSongFailed, folder, track,
                                               played.error().message));
  }
}

// sound.c: loadMusicFont. The font before is let go; the mixer keeps it until the new song starts.
const MusicPlayer::LoadedFont* MusicPlayer::load(std::int64_t font) {
  if (loaded_ && loaded_->font == font) {
    return &*loaded_;
  }
  loaded_.reset();
  if (failedFonts_.contains(font)) {
    return nullptr;
  }
  const std::string folder = folderOf(font);
  core::logDebug("[port:audio] loadMusicFont (sound.c:738): {}", folder);
  const auto fail = [&](const std::string& why) -> const LoadedFont* {
    core::logWarning("{}", core::formatMessage(messages::MusicFontFailed, folder, why));
    failedFonts_.insert(font);
    return nullptr;
  };
  auto metaBytes = readMusicAsset(*files_, folder + "/font_meta");
  if (!metaBytes) {
    return fail(metaBytes.error().message);
  }
  auto meta = assets::readMusicFont(
      std::string_view{reinterpret_cast<const char*>(metaBytes->data()), metaBytes->size()});
  if (!meta) {
    return fail(meta.error().message);
  }
  auto sf2 = readMusicAsset(*files_, folder + "/font");
  if (!sf2) {
    return fail(sf2.error().message);
  }
  auto synth = audio::SoundFont::load(*sf2);
  if (!synth) {
    return fail(synth.error().message);
  }
  loaded_ = LoadedFont{.font = font, .synth = std::move(*synth), .meta = std::move(*meta)};
  return &*loaded_;
}

} // namespace dwe::session
