#include "card_duel/CardTableMusic.hpp"

#include <algorithm>
#include <memory>
#include <utility>
#include <vector>

#include "card_duel/CardDuelScreen.hpp"

namespace dwe::app {

namespace {

namespace duel = game::card_duel;
using audio::VoiceId;
using audio::VolumeControl;
using game::ambience::ClipState;

// The seconds of each change (docs/modules/game/card_duel.md, Music).
constexpr double SongOut = 0.8;
constexpr double SongBack = 1.5;
constexpr double TenseIn = 1.2;
constexpr double TenseOut = 2.5;
constexpr double TableOut = 0.4;
constexpr double EndingOut = 0.6;

float approach(float level, float towards, double seconds, double rise, double fall) {
  const auto step = static_cast<float>(seconds / (towards > level ? rise : fall));
  return std::clamp(towards, level - step, level + step);
}

bool heard(const audio::Audio& audio) {
  return audio.volume(VolumeControl::Music) > 0.0F && audio.volume(VolumeControl::Master) > 0.0F;
}

// Whether a part needs no more waiting; one the table has no file for never does.
bool settled(ClipLoader& clips, const std::string& file) {
  return file.empty() || clips.state(file) != ClipState::Loading;
}

audio::PlayRequest request(CardTableVoices::Clip clip, float gain) {
  return {.clip = std::move(clip), .bus = audio::Bus::Music, .gain = gain};
}

// An order only for what changed.
void setLevel(audio::Audio& audio, const std::optional<VoiceId>& voice, float was, float level) {
  if (voice && was != level) {
    audio.setGain(*voice, level);
  }
}

void letGo(audio::Audio& audio, std::optional<VoiceId>& voice) {
  if (voice) {
    audio.stop(*voice);
    voice.reset();
  }
}

} // namespace

CardTableMoment cardTableMoment(const CardDuelScreen& screen) {
  const CardDuelTable& table = screen.table();
  const CardDuelPlay& play = table.play();
  CardTableMoment moment{.duel = screen.shown().duels,
                         .open = table.view() == CardDuelView::Duel,
                         .lesson = table.lesson() != nullptr};
  if (const duel::DuelState* board = play.board()) {
    moment.tense = std::ranges::any_of(board->players, [&](const duel::PlayerState& side) {
      return side.wins + 1 >= board->rules.winsNeeded;
    });
  }
  if (!moment.open || play.pages().first() == nullptr) {
    moment.result = play.result();
  }
  return moment;
}

bool CardTableVoices::startTable(Clip calm, Clip tense) {
  if (calm == nullptr) {
    return false;
  }
  std::vector<audio::PlayRequest> parts{request(std::move(calm), 1.0F)};
  if (tense != nullptr) {
    parts.push_back(request(std::move(tense), 0.0F));
  }
  const auto started = audio_->playAll(parts);
  if (!started) {
    return false;
  }
  calm_ = started->front();
  if (started->size() > 1) {
    tense_ = started->back();
  }
  levels_.table = 1.0F;
  levels_.tense = 0.0F;
  return true;
}

void CardTableVoices::startEnding(Clip clip) {
  if (clip == nullptr) {
    return;
  }
  if (const auto voice = audio_->play(request(std::move(clip), 1.0F))) {
    ending_ = *voice;
    levels_.ending = 1.0F;
  }
}

void CardTableVoices::fade(double seconds, const Levels& towards) {
  const Levels was = levels_;
  levels_.song = approach(was.song, towards.song, seconds, SongBack, SongOut);
  levels_.table = approach(was.table, towards.table, seconds, TableOut, TableOut);
  levels_.tense = approach(was.tense, towards.tense, seconds, TenseIn, TenseOut);
  levels_.ending = approach(was.ending, towards.ending, seconds, EndingOut, EndingOut);
  if (was.song != levels_.song) {
    audio_->setVolume(VolumeControl::Song, levels_.song);
  }
  if (levels_.table <= 0.0F) {
    letGo(*audio_, calm_);
    letGo(*audio_, tense_);
  }
  setLevel(*audio_, calm_, was.table, levels_.table);
  setLevel(*audio_, tense_, was.table * was.tense, levels_.table * levels_.tense);
  setLevel(*audio_, ending_, was.ending, levels_.ending);
}

void CardTableVoices::stopEnding() {
  letGo(*audio_, ending_);
  levels_.ending = 0.0F;
}

void CardTableVoices::stop() {
  letGo(*audio_, calm_);
  letGo(*audio_, tense_);
  letGo(*audio_, ending_);
  levels_ = {.song = levels_.song};
}

bool CardTableVoices::endingPlays() const {
  return ending_ && audio_->isActive(*ending_) && levels_.ending > 0.0F;
}

CardTableMusic::~CardTableMusic() {
  voices_.stop();
  audio_->setVolume(VolumeControl::Song, 1.0F);
}

void CardTableMusic::update(double seconds, const CardTableMoment& moment,
                            const CardTableScore& score) {
  clips_.update(seconds);
  if (moment.open && moment.duel != duel_) {
    begin(moment, score);
  }
  follow(moment, score);
  const bool ending = stage_ == Stage::Ending;
  const bool cut = ending && endsAtTable_ && !moment.open;
  const bool table = stage_ == Stage::Table;
  voices_.fade(seconds, {.song = table || (ending && !cut) ? 0.0F : 1.0F,
                         .table = table ? 1.0F : 0.0F,
                         .tense = moment.tense || !table ? 1.0F : 0.0F,
                         .ending = ending && !cut ? 1.0F : 0.0F});
  if (stage_ == Stage::Song && !voices_.tablePlays() && clips_.clipCount() > 0) {
    clips_.clear();
  }
}

void CardTableMusic::begin(const CardTableMoment& moment, const CardTableScore& score) {
  voices_.stop();
  duel_ = moment.duel;
  lesson_ = moment.lesson;
  stage_ = score.track.calm.empty() ? Stage::Song : Stage::Loading;
}

void CardTableMusic::follow(const CardTableMoment& moment, const CardTableScore& score) {
  const bool over = !moment.open || moment.result != duel::MatchResult::Playing;
  switch (stage_) {
  case Stage::Song:
    break;
  case Stage::Loading:
    if (over) {
      stage_ = Stage::Song;
    } else if (heard(*audio_)) {
      load(score);
    }
    break;
  case Stage::Table:
    if (over) {
      end(moment, score);
    } else {
      // Asked for in time, so an ending is there when the duel ends.
      settled(clips_, score.won);
      settled(clips_, score.lost);
    }
    break;
  case Stage::Ending:
    if (!voices_.endingPlays()) {
      voices_.stopEnding();
      stage_ = Stage::Song;
    }
    break;
  }
}

void CardTableMusic::load(const CardTableScore& score) {
  const bool calm = settled(clips_, score.track.calm);
  const bool tense = settled(clips_, score.track.tense);
  if (calm && tense) {
    const bool plays =
        voices_.startTable(clips_.clip(score.track.calm), clips_.clip(score.track.tense));
    stage_ = plays ? Stage::Table : Stage::Song;
  }
}

void CardTableMusic::end(const CardTableMoment& moment, const CardTableScore& score) {
  stage_ = Stage::Ending;
  endsAtTable_ = moment.open;
  // Leaving the lesson is no defeat.
  if (moment.open || !lesson_) {
    voices_.startEnding(
        clips_.clip(moment.result == duel::MatchResult::Won ? score.won : score.lost));
  }
}

} // namespace dwe::app
