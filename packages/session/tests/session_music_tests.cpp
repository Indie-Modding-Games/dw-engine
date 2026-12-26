#include <Audio.hpp>
#include <AudioOutput.hpp>
#include <CoreLog.hpp>
#include <FileSystem.hpp>
#include <SessionMusic.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "LogCounter.hpp"
#include "packages/engine/assets/tests/media_fixtures.hpp"

namespace {

// A font with a day song (0) and a night song (1).
constexpr std::string_view TwoSongs = R"(tracks:
- {track: 0, file: "track_00.mid", plays: forever}
- {track: 1, file: "track_01.mid", plays: forever}
)";

void addFont(dwe::assets::MemoryFileSystem& memory, int font) {
  const std::string folder = std::format("pack/music/{:03}/", font);
  memory.addFile(folder + "font_meta.yaml", TwoSongs);
  memory.addFile(folder + "font.sf2", dwe::assets::testing::soundFontFile());
  memory.addFile(folder + "track_00.mid", dwe::assets::testing::midiFile());
  memory.addFile(folder + "track_01.mid", dwe::assets::testing::midiFile());
}

dwe::assets::VirtualFileSystem mountedFonts(dwe::assets::MemoryFileSystem& memory) {
  memory.addFile("pack/pack.yaml", "id: base\nversion: 1.0.0\nlayer: base\n");
  addFont(memory, 1);
  addFont(memory, 28);
  const std::vector<std::filesystem::path> roots{"pack"};
  return dwe::assets::VirtualFileSystem::mount(memory, roots).value();
}

// How many songs start (sound.c: seqPlay) and how many stop (sound.c: stopBGM) from now on.
struct MusicLog {
  std::shared_ptr<const std::size_t> starts =
      dwe::session::testing::countLogLinesWith("seqPlay (sound.c:488)");
  std::shared_ptr<const std::size_t> stops =
      dwe::session::testing::countLogLinesWith("stopBGM (sound.c:779)");
};

struct MusicRig {
  dwe::assets::MemoryFileSystem memory;
  dwe::assets::VirtualFileSystem files{mountedFonts(memory)};
  dwe::audio::Audio audio{std::make_unique<dwe::audio::NullOutput>()};
  std::int32_t hour = 12;
  dwe::session::SessionMusic music{audio, files,
                                   dwe::session::MusicFacts{.mode = [] { return std::int64_t{0}; },
                                                            .hour = [this] { return hour; }}};

  // map.c: changeMap: the map's head section, with its set_bgm when it has one.
  void enterMap(std::optional<std::int64_t> font) {
    music.enterMap();
    if (font) {
      music.playBgm(*font);
    }
    music.mapHeadDone();
  }
};

} // namespace

TEST_CASE("every map plays its song from the start, as the original") {
  MusicRig rig;
  const MusicLog log;
  rig.enterMap(28);
  rig.enterMap(28);
  rig.enterMap(28);
  CHECK(*log.starts == 3);
}

TEST_CASE("continuous music lets the song of the maps that share it go on and changes it once") {
  MusicRig rig;
  rig.music.setContinuousMusic(true);
  const MusicLog log;
  rig.enterMap(28);
  rig.enterMap(28);
  rig.enterMap(28);
  CHECK(*log.starts == 1);
  CHECK(*log.stops == 1);
  // Another font: cut and the new song from its start, then it goes on across its maps.
  rig.enterMap(1);
  rig.enterMap(1);
  CHECK(*log.starts == 2);
  REQUIRE(rig.music.activeSong().has_value());
  CHECK(rig.music.activeSong()->font == 1);
}

TEST_CASE("continuous music changes the song when the hour picks the night one") {
  MusicRig rig;
  rig.music.setContinuousMusic(true);
  const MusicLog log;
  rig.enterMap(28);
  rig.hour = 22;
  rig.enterMap(28);
  CHECK(*log.starts == 2);
  REQUIRE(rig.music.activeSong().has_value());
  CHECK(rig.music.activeSong()->track == 1);
}

TEST_CASE("a map whose head picks no song is silent") {
  for (const bool continuous : {false, true}) {
    MusicRig rig;
    rig.music.setContinuousMusic(continuous);
    rig.enterMap(28);
    const MusicLog log;
    rig.enterMap(std::nullopt);
    CHECK(*log.stops == 1);
    CHECK_FALSE(rig.music.activeSong().has_value());
    // The next map's song starts again.
    rig.enterMap(28);
    CHECK(*log.starts == 1);
  }
}

TEST_CASE("a script's set_bgm outside a map change plays the song from its start") {
  MusicRig rig;
  rig.music.setContinuousMusic(true);
  rig.enterMap(28);
  const MusicLog log;
  rig.music.playBgm(28);
  CHECK(*log.starts == 1);
}

TEST_CASE("a source that does not exist warns once and plays nothing; a stop says nothing") {
  MusicRig rig;
  const MusicLog log;
  const auto warnings =
      dwe::session::testing::countLogLines([](dwe::core::LogLevel level, std::string_view message) {
        return level == dwe::core::LogLevel::Warning && message.contains("there is no source");
      });
  rig.enterMap(28);
  rig.music.playBgm(0xFF);
  CHECK(*warnings == 0);
  rig.enterMap(36);
  rig.enterMap(36);
  CHECK(*warnings == 1);
  rig.enterMap(0);
  CHECK(*warnings == 2);
  CHECK(*log.starts == 1);
}

TEST_CASE("the game's song stops when the game ends, so the title screen is silent") {
  dwe::assets::MemoryFileSystem memory;
  const dwe::assets::VirtualFileSystem files{mountedFonts(memory)};
  dwe::audio::Audio audio{std::make_unique<dwe::audio::NullOutput>()};
  std::optional<MusicLog> playing;
  {
    dwe::session::SessionMusic music{
        audio, files,
        dwe::session::MusicFacts{.mode = [] { return std::int64_t{0}; },
                                 .hour = [] { return std::int32_t{12}; }}};
    music.enterMap();
    music.playBgm(28);
    music.mapHeadDone();
    REQUIRE(music.activeSong().has_value());
    playing.emplace();
  }
  // main.c: cleanupGame then finalizeMusic.
  CHECK(*playing->stops == 1);
}

TEST_CASE("a movie over the field holds its music and the map's song starts again after it") {
  MusicRig rig;
  rig.enterMap(28);
  const MusicLog log;
  rig.music.holdForMovie();
  CHECK(rig.music.player().held());
  CHECK(*log.stops == 1);
  // What the field asks for meanwhile does not play over the movie.
  rig.enterMap(1);
  rig.music.updateBgm();
  CHECK(*log.starts == 0);
  rig.music.releaseAfterMovie();
  CHECK_FALSE(rig.music.player().held());
  CHECK(*log.starts == 1);
  REQUIRE(rig.music.activeSong().has_value());
  CHECK(rig.music.activeSong()->font == 1);
  // A second release plays nothing more.
  rig.music.releaseAfterMovie();
  CHECK(*log.starts == 1);
}

TEST_CASE(
    "std_main.c STD_combatMain: a tournament match plays the arena's song, not the battle's") {
  MusicRig rig;
  rig.enterMap(28);
  const MusicLog log;
  // No data/music.yaml here: a battle would have no song, the match has its own.
  rig.music.battle().start({.firstEnemy = "rival",
                            .firstEnemyType = std::nullopt,
                            .scripted = true,
                            .song = dwe::session::MusicSong{.font = 1, .track = 1}});
  CHECK(*log.starts == 1);
  rig.music.battle().start(
      {.firstEnemy = "rival", .firstEnemyType = std::nullopt, .scripted = true, .song = {}});
  CHECK(*log.starts == 1);
}
