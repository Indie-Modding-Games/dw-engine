#include <AssetsReadById.hpp>
#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <SessionMessages.hpp>
#include <SessionMusic.hpp>

#include <cstddef>
#include <string>
#include <string_view>
#include <utility>

namespace dwe::session {

namespace {

// script_interp.c: playBGM, the font that stops the music.
constexpr std::int64_t StopFont = 0xFF;
// script_interp.c: handleMusicOverride, mode 0: the day song from 6:00 to 20:59, the night one
// otherwise.
constexpr std::int64_t DayNightMode = 0;
constexpr std::int64_t DaySongMode = 1;
constexpr std::int32_t DayStart = 6;
constexpr std::int32_t NightStart = 21;
constexpr std::string_view MusicTableId = "data/music";

} // namespace

// script_interp.c: handleMusicOverride. Mode 0 picks the day or the night song of the font, mode 1
// the first one, and the modes of data/music.yaml's field_overrides a fixed font and song. Any
// other mode leaves the song unset in the original; here it plays the font's first song.
std::pair<std::int64_t, std::int64_t> MusicChoice::fieldSong(std::int64_t font) {
  const std::int64_t mode = facts_.mode ? facts_.mode() : DayNightMode;
  if (mode == DayNightMode) {
    const std::int32_t hour = facts_.hour ? facts_.hour() : DayStart;
    return {font, hour >= DayStart && hour < NightStart ? 0 : 1};
  }
  if (mode == DaySongMode) {
    return {font, 0};
  }
  if (const assets::MusicTable* music = table(); music != nullptr) {
    if (const assets::FieldMusicOverride* fixed = music->overrideOf(mode); fixed != nullptr) {
      return {fixed->font, fixed->track};
    }
  }
  return {font, 0};
}

// btl.c: loadBattleData. The original checks the type of the first enemy for the boss and of the
// enemy that started the battle for the rest; here both are the first enemy.
std::int64_t MusicChoice::battleTrack(const assets::BattleMusic& battle,
                                      const BattleMusicFacts& facts) const {
  if (facts.firstEnemy == battle.boss) {
    return battle.bossTrack;
  }
  if (facts.scripted) {
    return battle.scriptedTrack;
  }
  const std::optional<std::int64_t> type = facts.firstEnemyType;
  if (type && *type >= battle.firstEnemyType && *type < battle.endEnemyType && table_) {
    const auto index = static_cast<std::size_t>(*type - battle.firstEnemyType);
    if (index < table_->enemyMusicMapping.size()) {
      return table_->enemyMusicMapping[index];
    }
  }
  return battle.defaultTrack;
}

// data/music.yaml, read once; a table that does not read warns once and leaves the music modes and
// the battle without their songs.
const assets::MusicTable* MusicChoice::table() {
  if (!std::exchange(tableRead_, true)) {
    auto read = [&]() -> core::Result<assets::MusicTable> {
      auto bytes = assets::readAssetById(*files_, MusicTableId);
      if (!bytes) {
        return std::unexpected{bytes.error()};
      }
      return assets::readMusicTable(
          std::string_view{reinterpret_cast<const char*>(bytes->data()), bytes->size()});
    }();
    if (read) {
      table_ = std::move(*read);
    } else {
      core::logWarning("{}", core::formatMessage(messages::MusicTableFailed, MusicTableId,
                                                 read.error().message));
    }
  }
  return table_ ? &*table_ : nullptr;
}

void BattleMusic::start(const BattleMusicFacts& facts) {
  battling_ = true;
  core::logDebug("[port:audio] scriptInstruction64to7E START_BATTLE (script_interp.c:1913): "
                 "stopBGM");
  MusicPlayer& player = music_->player();
  player.stop();
  if (facts.song) {
    core::logDebug("[port:audio] STD_combatMain (std_main.c:5589): playMusic(STD_MUSIC {}, {})",
                   facts.song->font, facts.song->track);
    player.play(facts.song->font, facts.song->track);
    return;
  }
  const assets::MusicTable* music = music_->choice().table();
  if (music == nullptr || !music->battle) {
    core::logDebug("[port:audio] loadBattleData (btl.c:346): {} has no battle music", MusicTableId);
    return;
  }
  const std::int64_t track = music_->choice().battleTrack(*music->battle, facts);
  core::logDebug("[port:audio] loadBattleData (btl.c:346): enemy={} scripted={} -> font={} "
                 "track={}",
                 facts.firstEnemy, facts.scripted, music->battle->font, track);
  player.play(music->battle->font, track);
}

void BattleMusic::end() {
  core::logDebug("[port:audio] BTL_deinitializeCombat (battle_main.c:814): stopBGM");
  music_->player().stop();
}

void BattleMusic::leave(bool won) {
  battling_ = false;
  if (!won) {
    return;
  }
  core::logDebug("[port:audio] startBattle (tamer.c:862): playBGM(ACTIVE_BGM_FONT)");
  music_->replayActive();
}

std::optional<MusicSong> SessionJukeboxMusic::activeSong() const {
  return music_->activeSong();
}

void SessionJukeboxMusic::playSong(MusicSong song) {
  music_->player().stop();
  music_->player().play(song.font, song.track);
}

void SessionJukeboxMusic::stopSong() {
  music_->player().stop();
}

void SessionJukeboxMusic::replayActive() {
  music_->replayActive();
}

SessionMusic::SessionMusic(audio::Audio& audio, const assets::VirtualFileSystem& files,
                           MusicFacts facts)
    : choice_(files, std::move(facts)), player_(audio, files) {}

SessionMusic::~SessionMusic() {
  core::logDebug("[port:audio] main (main.c:3525-3526): cleanupGame, finalizeMusic");
  player_.stop();
}

void SessionMusic::playBgm(std::int64_t font) {
  core::logDebug("[port:audio] playBGM (script_interp.c:2587): font={}", font);
  if (font == StopFont) {
    resetBgm();
    return;
  }
  const auto [chosen, track] = choice_.fieldSong(font);
  core::logDebug("[port:audio] handleMusicOverride (script_interp.c:1584): font={} -> font={} "
                 "track={}",
                 font, chosen, track);
  active_ = MusicSong{.font = chosen, .track = track};
  if (std::exchange(carrying_, false) && player_.playing(chosen, track)) {
    core::logDebug("[port:audio] continuous music: font={} track={} goes on", chosen, track);
    return;
  }
  player_.stop();
  player_.play(chosen, track);
}

void SessionMusic::resetBgm() {
  core::logDebug("[port:audio] resetBGM (script_interp.c:2377)");
  carrying_ = false;
  active_.reset();
  player_.stop();
}

void SessionMusic::enterMap() {
  if (!continuous_) {
    resetBgm();
    return;
  }
  core::logDebug("[port:audio] resetBGM (script_interp.c:2852) held: continuous music");
  active_.reset();
  carrying_ = player_.playingAny();
}

void SessionMusic::mapHeadDone() {
  if (std::exchange(carrying_, false)) {
    core::logDebug("[port:audio] the map head picked no song: stopBGM");
    player_.stop();
  }
}

void SessionMusic::updateBgm() {
  if (battle_.battling()) {
    return;
  }
  if (!active_) {
    if (player_.playingAny()) {
      resetBgm();
    }
    return;
  }
  const MusicSong was = *active_;
  const auto [font, track] = choice_.fieldSong(was.font);
  if (font == was.font && track == was.track) {
    return;
  }
  core::logDebug("[port:audio] updateBGM (script_interp.c:2607): font={} track={} -> font={} "
                 "track={}",
                 was.font, was.track, font, track);
  active_ = MusicSong{.font = font, .track = track};
  player_.stop();
  player_.play(font, track);
}

void SessionMusic::holdForMovie() {
  core::logDebug("[port:audio] main (main.c:3441): finalizeMusic before the movie");
  player_.stop();
  player_.hold();
}

void SessionMusic::releaseAfterMovie() {
  if (!player_.release()) {
    return;
  }
  core::logDebug("[port:audio] main (main.c:3443): initializeMusic after the movie");
  if (active_ && !battle_.battling()) {
    player_.play(active_->font, active_->track);
  }
}

void SessionMusic::replayActive() {
  if (active_) {
    playBgm(active_->font);
  } else {
    resetBgm();
  }
}

} // namespace dwe::session
