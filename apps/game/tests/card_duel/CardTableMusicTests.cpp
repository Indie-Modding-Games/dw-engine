#include <Audio.hpp>
#include <AudioOutput.hpp>
#include <StandInBasePacks.hpp>

#include <doctest/doctest.h>

#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <thread>

#include "card_duel/CardTableMusic.hpp"

using namespace dwe::app;
using dwe::audio::VolumeControl;
using dwe::game::card_duel::MatchResult;

namespace {

constexpr double Frame = 1.0 / 60.0;
constexpr std::uint32_t Rate = 8000;

// A quiet mono sound of so many seconds.
std::string wav(std::uint32_t seconds) {
  std::string file;
  const auto number = [&](std::uint32_t value, int bytes) {
    for (int byte = 0; byte < bytes; ++byte) {
      file.push_back(static_cast<char>((value >> (8 * byte)) & 0xFFU));
    }
  };
  const std::uint32_t size = seconds * Rate * 2;
  file += "RIFF";
  number(size + 36, 4);
  file += "WAVEfmt ";
  number(16, 4);
  number(1, 2);
  number(1, 2);
  number(Rate, 4);
  number(Rate * 2, 4);
  number(2, 2);
  number(16, 2);
  file += "data";
  number(size, 4);
  file.append(size, '\1');
  return file;
}

struct Table {
  dwe::test_support::StandInBasePacks packs{DWE_GAME_PACK,
                                            {{"duel/calm.wav", wav(60)},
                                             {"duel/tense.wav", wav(60)},
                                             {"duel/won.wav", wav(1)},
                                             {"duel/lost.wav", wav(1)}}};
  dwe::audio::Audio audio{std::make_unique<dwe::audio::NullOutput>()};
  CardTableMusic music{audio, packs.files()};
  CardTableScore score{.track = {.calm = "duel/calm", .tense = "duel/tense"},
                       .won = "duel/won",
                       .lost = "duel/lost"};
  CardTableMoment moment{.duel = 1, .open = true};

  void play(double seconds) {
    for (double at = 0.0; at < seconds; at += Frame) {
      music.update(Frame, moment, score);
      audio.update(Frame);
    }
  }

  // Frames until the table's music sounds, its files read on their own thread, ten seconds at most.
  bool begins() {
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds{10};
    while (music.levels().table < 1.0F && std::chrono::steady_clock::now() < end) {
      play(Frame / 2.0);
      std::this_thread::sleep_for(std::chrono::milliseconds{1});
    }
    // The endings are asked for once it plays.
    std::this_thread::sleep_for(std::chrono::milliseconds{50});
    play(1.0);
    return music.levels().table == 1.0F;
  }
};

} // namespace

TEST_CASE("the table's music takes the song's place and gives it back after the ending") {
  Table table;
  REQUIRE(table.begins());
  CHECK(table.audio.activeVoiceCount() == 2);
  CHECK(table.audio.volume(VolumeControl::Song) == 0.0F);

  table.moment.result = MatchResult::Won;
  table.play(0.5);
  CHECK(table.music.levels().table == 0.0F);
  CHECK(table.music.levels().ending == 1.0F);
  CHECK(table.audio.activeVoiceCount() == 1);
  CHECK(table.audio.volume(VolumeControl::Song) == 0.0F);

  table.play(2.5);
  CHECK(table.audio.activeVoiceCount() == 0);
  CHECK(table.audio.volume(VolumeControl::Song) == 1.0F);
  CHECK(table.music.clipCount() == 0);
}

TEST_CASE("the tense part grows while somebody is one win away and leaves slowly") {
  Table table;
  REQUIRE(table.begins());
  CHECK(table.music.levels().tense == 0.0F);
  table.moment.tense = true;
  table.play(1.3);
  CHECK(table.music.levels().tense == 1.0F);
  CHECK(table.music.levels().table == 1.0F);
  table.moment.tense = false;
  table.play(1.25);
  CHECK(table.music.levels().tense == doctest::Approx(0.5F).epsilon(0.05));
}

TEST_CASE("leaving a duel plays the defeat, and a lesson left plays nothing") {
  for (const bool lesson : {false, true}) {
    CAPTURE(lesson);
    Table table;
    table.moment.lesson = lesson;
    REQUIRE(table.begins());
    table.moment = {.duel = 1, .open = false, .result = MatchResult::Lost};
    table.play(0.5);
    CHECK(table.audio.activeVoiceCount() == (lesson ? 0U : 1U));
  }
}

TEST_CASE("closing the table cuts its ending short, and a rematch starts the music again") {
  Table table;
  REQUIRE(table.begins());
  table.moment.result = MatchResult::Lost;
  table.play(0.1);
  table.moment.open = false;
  table.play(0.7);
  CHECK(table.audio.activeVoiceCount() == 0);
  table.moment = {.duel = 2, .open = true};
  CHECK(table.begins());
}

TEST_CASE("a table without its files, and a silent player, leave the song alone") {
  Table table;
  SUBCASE("no file") {
    table.score.track = {.calm = "duel/no_such_music", .tense = {}};
    table.play(0.5);
    CHECK(table.music.clipCount() == 0);
  }
  SUBCASE("no volume") {
    table.audio.setVolume(VolumeControl::Music, 0.0F);
    table.play(0.5);
    CHECK(table.music.clipCount() == 0);
  }
  CHECK(table.audio.activeVoiceCount() == 0);
  CHECK(table.audio.volume(VolumeControl::Song) == 1.0F);
}
