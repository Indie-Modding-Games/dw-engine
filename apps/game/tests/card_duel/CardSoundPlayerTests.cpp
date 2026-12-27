#include <Audio.hpp>
#include <AudioOutput.hpp>
#include <FileSystem.hpp>
#include <StandInBasePacks.hpp>
#include <TestPackMount.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <array>
#include <chrono>
#include <format>
#include <memory>
#include <string>
#include <thread>

#include "card_duel/CardSoundPlayer.hpp"
#include "card_duel/SilentWav.hpp"

using namespace dwe::app;

namespace {

constexpr double SoundStep = 1.0 / 60.0;
constexpr const char* Sounds = "sounds:\n"
                               "- {name: draw, volume: 0.5, files: [duel/draw_1, duel/draw_2]}\n"
                               "- {name: place, volume: 0.5, files: [duel/place]}\n"
                               "- {name: turn, volume: 0.5, files: [duel/turn]}\n"
                               "- {name: hit, volume: 0.5, files: [duel/hit]}\n"
                               "- {name: lost, volume: 0.5, files: [duel/lost]}\n";

// The base pack alone: the game pack over it would answer with its own shorter sounds.
class OwnSounds {
public:
  OwnSounds() {
    memory_.addFile("base/pack.yaml", dwe::test_support::StandInBaseManifest);
    memory_.addFile("base/duel/sounds.yaml", Sounds);
    for (const char* name : {"draw_1", "draw_2", "place", "turn", "hit"}) {
      memory_.addFile(std::format("base/duel/{}.wav", name), test::silentWav(2));
    }
    const std::array packs{dwe::test_support::enginePack(memory_, "base")};
    files_ = dwe::test_support::mountTestPacks(packs);
  }

  [[nodiscard]] const dwe::assets::VirtualFileSystem& files() const { return *files_; }

private:
  dwe::assets::MemoryFileSystem memory_;
  std::unique_ptr<dwe::assets::VirtualFileSystem> files_;
};

struct Cards {
  OwnSounds packs;
  dwe::audio::Audio audio{std::make_unique<dwe::audio::NullOutput>()};
  CardSoundPlayer sounds{audio, packs.files()};

  void frames(int count) {
    for (int frame = 0; frame < count; ++frame) {
      sounds.update(SoundStep);
      audio.update(SoundStep);
    }
  }

  bool getReady() {
    sounds.ask("");
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds{10};
    while (!sounds.ready() && std::chrono::steady_clock::now() < end) {
      frames(1);
      std::this_thread::sleep_for(std::chrono::milliseconds{1});
    }
    return sounds.ready();
  }
};

} // namespace

TEST_CASE("two cards that move at once sound once, and again a moment later") {
  Cards cards;
  REQUIRE(cards.getReady());
  CHECK(cards.audio.activeVoiceCount() == 0);
  cards.sounds.ask("draw");
  cards.sounds.ask("draw");
  CHECK(cards.audio.activeVoiceCount() == 1);
  cards.frames(5);
  cards.sounds.ask("draw");
  CHECK(cards.audio.activeVoiceCount() == 2);
}

TEST_CASE("a fourth card sound takes the place of the oldest") {
  Cards cards;
  REQUIRE(cards.getReady());
  for (const char* name : {"draw", "place", "turn", "hit"}) {
    cards.sounds.ask(name);
  }
  cards.frames(12);
  CHECK(cards.audio.activeVoiceCount() == 3);
}

TEST_CASE("a card sound nobody has, or whose file is missing, is silent") {
  Cards cards;
  REQUIRE(cards.getReady());
  cards.sounds.ask("thunder");
  cards.sounds.ask("lost");
  CHECK(cards.audio.activeVoiceCount() == 0);
}
