#pragma once

#include <AssetsMusic.hpp>
#include <Audio.hpp>
#include <MusicPlayer.hpp>
#include <SessionJukebox.hpp>
#include <StoryPorts.hpp>
#include <VirtualFileSystem.hpp>

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>

namespace dwe::session {

// What the music reads from the rest of the game.
struct MusicFacts {
  // The story's music mode, variable 245 (script_interp.c: handleMusicOverride).
  std::function<std::int64_t()> mode;
  // The hour of the game clock.
  std::function<std::int32_t()> hour;
};

// The first enemy of a battle and how the battle started, for its song (btl.c: loadBattleData).
struct BattleMusicFacts {
  // The species id of the first enemy, and its type in the original's Digimon table.
  std::string firstEnemy;
  std::optional<std::int64_t> firstEnemyType;
  bool scripted = false;
  // A song of its own instead of the battle's: a tournament match's (std_main.c: STD_combatMain,
  // playMusic(STD_MUSIC, 2)).
  std::optional<MusicSong> song;
};

// Which song the story's font picks under the music mode and the hour, and a battle's song
// (script_interp.c: handleMusicOverride, btl.c: loadBattleData), from data/music.yaml read on first
// use; a table that does not read warns once.
class MusicChoice {
public:
  MusicChoice(const assets::VirtualFileSystem& files, MusicFacts facts)
      : files_(&files), facts_(std::move(facts)) {}

  // handleMusicOverride: the font and song the story's font plays now.
  [[nodiscard]] std::pair<std::int64_t, std::int64_t> fieldSong(std::int64_t font);
  [[nodiscard]] std::int64_t battleTrack(const assets::BattleMusic& battle,
                                         const BattleMusicFacts& facts) const;
  const assets::MusicTable* table();

private:
  const assets::VirtualFileSystem* files_;
  MusicFacts facts_;
  std::optional<assets::MusicTable> table_;
  bool tableRead_ = false;
};

class SessionMusic;

// The battle's songs (script_interp.c: START_BATTLE, btl.c: loadBattleData, tamer.c: startBattle).
class BattleMusic {
public:
  explicit BattleMusic(SessionMusic* music) : music_(music) {}

  // START_BATTLE and loadBattleData: stops the field's music and plays the battle's song.
  void start(const BattleMusicFacts& facts);
  // battle_main.c: BTL_handleVictorySequence and BTL_deinitializeCombat: the battle's song stops.
  void end();
  // tamer.c: startBattle, back on the field: a victory plays the field's song again from the start;
  // after a defeat or an escape the music stays stopped.
  void leave(bool won);
  // tamer.c: GAME_STATE: the clock does not update the music during a battle.
  [[nodiscard]] bool battling() const { return battling_; }

private:
  SessionMusic* music_;
  bool battling_ = false;
};

// The jukebox's music (shop/script_menu.c: jukeboxFillTitleList, tickJukeboxMenu, openJukebox).
class SessionJukeboxMusic final : public JukeboxMusic {
public:
  explicit SessionJukeboxMusic(SessionMusic* music) : music_(music) {}

  [[nodiscard]] std::optional<MusicSong> activeSong() const override;
  void playSong(MusicSong song) override;
  void stopSong() override;
  void replayActive() override;

private:
  SessionMusic* music_;
};

// The original's background music on the game's audio (apps/docs/architecture/audio.md, "Music
// (stretch 3)"): the story's set_bgm and stop_bgm pick a font, the music mode and the hour its
// song (choice), and music/<font>/ holds the SoundFont, the songs and font_meta.yaml (player).
// data/music.yaml gives the fixed songs of the music modes and the battle's songs (battle).
class SessionMusic final : public game::story::MusicPort {
public:
  // The audio and the file system must outlive the session.
  SessionMusic(audio::Audio& audio, const assets::VirtualFileSystem& files, MusicFacts facts);
  // main.c: main, cleanupGame then finalizeMusic: the game's song ends with the game, so the title
  // screen it goes back to (or the ending's movie) is silent, as the original's.
  ~SessionMusic() override;

  void playBgm(std::int64_t font) override;
  void resetBgm() override;
  // map.c: changeMap and the head's set_script (script_interp.c: scriptInstructionFBtoFF,
  // resetBGM): the original cuts the music on every map and the head's set_bgm plays the map's song
  // from its start. With continuous music the song playing goes on until the head picks one.
  void enterMap() override;
  // A head that picked no song leaves the map silent, as in the original.
  void mapHeadDone() override;

  // Continuous music (an engine improvement, the option continuous_music): a map whose song is the
  // one playing lets it go on instead of playing it again from its start; a map with another song
  // or none still changes it at once. Off, every map plays its song from the start, as the
  // original does.
  void setContinuousMusic(bool on) { continuous_ = on; }
  [[nodiscard]] bool continuousMusic() const { return continuous_; }

  // script_interp.c: updateBGM, each tick of the game clock: the song again when the mode or the
  // hour picks another one. Nothing during a battle.
  void updateBgm();

  // main.c: main, around playMovie: finalizeMusic stops the music before a movie and
  // initializeMusic lets it play again after it. While held, nothing the game asks plays, so a
  // movie over a loaded field is silent but for its own sound; on release the song the story
  // asked for meanwhile starts from its beginning, as the field's head plays it after the movie in
  // the original.
  void holdForMovie();
  void releaseAfterMovie();

  // script_interp.c: ACTIVE_BGM_FONT and ACTIVE_BGM_TRACK, the song the story asked for.
  [[nodiscard]] std::optional<MusicSong> activeSong() const { return active_; }
  // script_interp.c: playBGM(ACTIVE_BGM_FONT): the map's song again from the start, or none.
  void replayActive();

  template <class Self>
  [[nodiscard]] auto& choice(this Self& self) {
    return std::forward_like<Self&>(self.choice_);
  }
  template <class Self>
  [[nodiscard]] auto& player(this Self& self) {
    return std::forward_like<Self&>(self.player_);
  }
  template <class Self>
  [[nodiscard]] auto& battle(this Self& self) {
    return std::forward_like<Self&>(self.battle_);
  }
  template <class Self>
  [[nodiscard]] auto& jukebox(this Self& self) {
    return std::forward_like<Self&>(self.jukebox_);
  }

private:
  MusicChoice choice_;
  MusicPlayer player_;
  BattleMusic battle_{this};
  SessionJukeboxMusic jukebox_{this};
  std::optional<MusicSong> active_;
  // The option continuous_music, and whether a map head runs with the song before it still on.
  bool continuous_ = false;
  bool carrying_ = false;
};

} // namespace dwe::session
