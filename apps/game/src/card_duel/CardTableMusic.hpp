#pragma once

#include <Audio.hpp>
#include <AudioClip.hpp>
#include <AudioVoice.hpp>
#include <CardDuelMatch.hpp>
#include <VirtualFileSystem.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>

#include "ambience/ClipLoader.hpp"
#include "card_duel/CardDuelLook.hpp"

namespace dwe::app {

class CardDuelScreen;

// What the table's music follows of the duel on the screen.
struct CardTableMoment {
  // The duels started so far: another number is another duel, a rematch too.
  std::uint32_t duel = 0;
  bool open = false;
  bool lesson = false;
  // Somebody is one win away.
  bool tense = false;
  // Playing while the pages of the last turn are still to be read.
  game::card_duel::MatchResult result = game::card_duel::MatchResult::Playing;
};

[[nodiscard]] CardTableMoment cardTableMoment(const CardDuelScreen& screen);

// The voices of a table's music on the Music bus, and the map's song that steps back for them.
class CardTableVoices {
public:
  // How loud each part is, from 0 to 1.
  struct Levels {
    float song = 1.0F;
    float table = 0.0F;
    float tense = 0.0F;
    float ending = 0.0F;
  };
  using Clip = std::shared_ptr<const audio::Clip>;

  explicit CardTableVoices(audio::Audio& audio) : audio_{&audio} {}

  // Both parts from their start and in step, the tense one silent; false when `calm` cannot play.
  bool startTable(Clip calm, Clip tense);
  void startEnding(Clip clip);
  // Moves every part towards silence (0) or its whole (1), each at its own pace, and lets go of the
  // table's once silent.
  void fade(double seconds, const Levels& towards);
  void stopEnding();
  // Every part but the song, at once.
  void stop();

  [[nodiscard]] const Levels& levels() const { return levels_; }
  [[nodiscard]] bool tablePlays() const { return calm_.has_value(); }
  [[nodiscard]] bool endingPlays() const;

private:
  audio::Audio* audio_;
  Levels levels_;
  std::optional<audio::VoiceId> calm_;
  std::optional<audio::VoiceId> tense_;
  std::optional<audio::VoiceId> ending_;
};

// The table's own music: the map's song steps back once the table's is ready, the tense part joins
// the calm one when the duel gets tight, an ending closes it and the song goes on from where it
// waited. A table without music leaves the song alone, and nothing is read while the music's volume
// is zero.
class CardTableMusic {
public:
  // Both must outlive it.
  CardTableMusic(audio::Audio& audio, const assets::VirtualFileSystem& files)
      : audio_{&audio}, clips_{files}, voices_{audio} {}
  ~CardTableMusic();
  CardTableMusic(const CardTableMusic&) = delete;
  CardTableMusic& operator=(const CardTableMusic&) = delete;
  CardTableMusic(CardTableMusic&&) = delete;
  CardTableMusic& operator=(CardTableMusic&&) = delete;

  // Once per frame, in real seconds.
  void update(double seconds, const CardTableMoment& moment, const CardTableScore& score);

  [[nodiscard]] const CardTableVoices::Levels& levels() const { return voices_.levels(); }
  [[nodiscard]] std::size_t clipCount() const { return clips_.clipCount(); }

private:
  enum class Stage : std::uint8_t {
    // The map's song: before, after and between duels.
    Song,
    Loading,
    Table,
    Ending,
  };

  void begin(const CardTableMoment& moment, const CardTableScore& score);
  void follow(const CardTableMoment& moment, const CardTableScore& score);
  void load(const CardTableScore& score);
  void end(const CardTableMoment& moment, const CardTableScore& score);

  audio::Audio* audio_;
  ClipLoader clips_;
  CardTableVoices voices_;
  Stage stage_ = Stage::Song;
  std::uint32_t duel_ = 0;
  bool lesson_ = false;
  // The ending began at the table: closing it cuts the ending short.
  bool endsAtTable_ = false;
};

} // namespace dwe::app
