#include <Audio.hpp>
#include <AudioOutput.hpp>
#include <CoreLog.hpp>
#include <FileSystem.hpp>
#include <SessionSound.hpp>
#include <SpeciesSounds.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "LogCounter.hpp"
#include "packages/engine/assets/tests/map_documents.hpp"

namespace {

// A mono 16-bit WAV of a few frames at 11025 Hz.
std::vector<std::byte> shortWav() {
  std::vector<std::byte> bytes;
  const auto put = [&](std::uint32_t value, int size) {
    for (int i = 0; i < size; ++i) {
      bytes.push_back(static_cast<std::byte>((value >> (8 * i)) & 0xFFU));
    }
  };
  const auto tag = [&](std::string_view text) {
    for (const char c : text) {
      bytes.push_back(static_cast<std::byte>(c));
    }
  };
  tag("RIFF");
  put(4 + 24 + 8 + 16, 4);
  tag("WAVEfmt ");
  put(16, 4);
  put(1, 2);
  put(1, 2);
  put(11025, 4);
  put(22050, 4);
  put(2, 2);
  put(16, 2);
  tag("data");
  put(16, 4);
  for (int i = 0; i < 8; ++i) {
    put(500, 2);
  }
  return bytes;
}

// A bank whose only sound has the given value.
std::string bankMeta(int value) {
  return std::string{R"(vab: {master_volume: 127}
programs:
- program: 0
  master_volume: 127
  pan: 64
  tones:
  - {tone: 0, center: 60, shift: 0, volume: 127, pan: 64, sample: 1, adsr: "80ff 5fd5"}
samples:
- {sample: 1, file: "sample_001.wav", rate: 11025}
sounds:
- {value: )"} +
         std::to_string(value) + ", program: 0, note: 60, tones: [0]}\n";
}

void addBank(dwe::assets::MemoryFileSystem& memory, const std::string& folder, int value) {
  memory.addFile("pack/sound/" + folder + "/bank_meta.yaml", bankMeta(value));
  memory.addFile("pack/sound/" + folder + "/sample_001.wav", shortWav());
}

// Fills the pack with the map table, the system bank and the bank of sound_id 9, and mounts it.
dwe::assets::VirtualFileSystem mountedPack(dwe::assets::MemoryFileSystem& memory) {
  memory.addFile("pack/pack.yaml", "id: base\nversion: 1.0.0\nlayer: base\n");
  // A pack that is not the engine's own names the maps it adds after itself and leaves their
  // numbers to the engine.
  std::string maps{dwe::assets::testing::FixtureTable};
  for (const std::string_view id : {"twna01", "room08", "map_119"}) {
    const std::string quoted = std::format("\"{}\"", id);
    maps.replace(maps.find(quoted), quoted.size(), std::format("\"base:{}\"", id));
  }
  for (const std::string_view index : {"  index: 104\n", "  index: 118\n", "  index: 119\n"}) {
    maps.erase(maps.find(index), index.size());
  }
  memory.addFile("pack/data/maps.yaml", maps);
  addBank(memory, "ss", 3);
  addBank(memory, "esall/009", 5);
  addBank(memory, "sb", 34);
  const std::vector<std::filesystem::path> roots{"pack"};
  return dwe::assets::VirtualFileSystem::mount(memory, roots).value();
}

struct SoundRig {
  dwe::assets::MemoryFileSystem memory;
  dwe::assets::VirtualFileSystem files{mountedPack(memory)};
  dwe::audio::Audio audio{std::make_unique<dwe::audio::NullOutput>()};
};

// Keeps the loudest sample of the mix.
class PeakOutput final : public dwe::audio::NullOutput {
public:
  explicit PeakOutput(float& peak) : peak_(&peak) {}

protected:
  void take(std::span<const float> frames) override {
    for (const float sample : frames) {
      *peak_ = std::max(*peak_, std::abs(sample));
    }
  }

private:
  float* peak_;
};

// How loud a sound of the second system bank plays, the bank having only that one.
float secondBankPeak(int value) {
  dwe::assets::MemoryFileSystem memory;
  addBank(memory, "sl", value);
  const dwe::assets::VirtualFileSystem files = mountedPack(memory);
  float peak = 0.0F;
  dwe::audio::Audio audio{std::make_unique<PeakOutput>(peak)};
  dwe::session::SessionSound sound{audio, files};
  sound.playSound(1, value);
  audio.update(0.1);
  return peak;
}

} // namespace

TEST_CASE("footsteps play at half the level of the second system bank's other sounds") {
  const float fall = secondBankPeak(3);
  REQUIRE(fall > 0.0F);
  for (const int step : {10, 12, 27}) {
    CAPTURE(step);
    CHECK(secondBankPeak(step) == doctest::Approx(fall / 2.0F).epsilon(0.02));
  }
  CHECK(secondBankPeak(15) == doctest::Approx(fall));
}

TEST_CASE("the story's slots play the system bank and the bank of the map") {
  SoundRig rig;
  dwe::session::SessionSound sound{rig.audio, rig.files};

  sound.playSound(0, 3);
  CHECK(rig.audio.activeVoiceCount() == 1);
  // No map yet, no second system bank in the packs, no such slot, no such sound: all silent.
  sound.playSound(8, 5);
  sound.playSound(1, 3);
  sound.playSound(4, 3);
  sound.playSound(0, 4);
  sound.playSound(0, -1);
  CHECK(rig.audio.activeVoiceCount() == 1);

  // twna01's sound_id is 9.
  sound.enterMap("base:twna01");
  sound.playSound(8, 5);
  CHECK(rig.audio.activeVoiceCount() == 2);
  // room08's is 7, which the packs do not have.
  sound.enterMap("base:room08");
  sound.playSound(8, 5);
  CHECK(rig.audio.activeVoiceCount() == 2);
}

TEST_CASE("a battle holds the battle bank in slot 8, and held sounds keep a handle") {
  SoundRig rig;
  dwe::session::SessionSound sound{rig.audio, rig.files};
  sound.enterMap("base:twna01");
  sound.startBattleBank();
  // The map's sound 5 is not in the battle bank; the battle's 34 is.
  sound.playSound(8, 5);
  CHECK(rig.audio.activeVoiceCount() == 0);
  sound.playSound(8, 34);
  CHECK(rig.audio.activeVoiceCount() == 1);

  const std::optional<std::int64_t> held = sound.playHeldSound(8, 34);
  REQUIRE(held.has_value());
  CHECK(rig.audio.activeVoiceCount() == 2);
  CHECK_FALSE(sound.playHeldSound(8, 5).has_value());
  sound.stopHeldSound(held.value_or(0));
  sound.stopHeldSound(held.value_or(0)); // a second stop finds nothing to stop

  // After a won battle the map's bank is back.
  sound.endBattleBank(true);
  sound.playSound(8, 5);
  CHECK(rig.audio.activeVoiceCount() == 3);
}

TEST_CASE("a won battle gives slot 8 back to the map's bank; a fled one keeps the battle's") {
  SoundRig rig;
  addBank(rig.memory, "esall/021", 1);
  const dwe::assets::VirtualFileSystem files =
      dwe::assets::VirtualFileSystem::mount(rig.memory, std::vector<std::filesystem::path>{"pack"})
          .value();
  dwe::session::SessionSound sound{rig.audio, files};
  sound.enterMap("base:twna01");
  // Routine 51's bank (0x15) in slot 8: the map's sound 5 is not in it.
  sound.useSceneBank(0x15);
  sound.playSound(8, 5);
  CHECK(rig.audio.activeVoiceCount() == 0);

  // battle_main.c: BTL_handleVictorySequence: loadMapSounds2(getMapSoundId) over the scene's.
  sound.startBattleBank();
  sound.endBattleBank(true);
  sound.playSound(8, 5);
  CHECK(rig.audio.activeVoiceCount() == 1);

  // A fled battle reloads nothing: the battle bank stays until a map loads.
  sound.startBattleBank();
  sound.endBattleBank(false);
  sound.playSound(8, 5);
  sound.playSound(8, 34);
  CHECK(rig.audio.activeVoiceCount() == 2);
  sound.enterMap("base:twna01");
  sound.playSound(8, 5);
  CHECK(rig.audio.activeVoiceCount() == 3);
  // A scene's bank replaces it too.
  sound.startBattleBank();
  sound.endBattleBank(false);
  sound.useSceneBank(std::nullopt);
  sound.playSound(8, 5);
  CHECK(rig.audio.activeVoiceCount() == 4);
}

namespace {

// How many warnings the log has from now on.
std::shared_ptr<const std::size_t> countWarnings() {
  return dwe::session::testing::countLogLines(
      [](dwe::core::LogLevel level, std::string_view /*message*/) {
        return level == dwe::core::LogLevel::Warning;
      });
}

} // namespace

TEST_CASE("a sound or a bank that fails warns once, across maps too") {
  SoundRig rig;
  dwe::session::SessionSound sound{rig.audio, rig.files};
  sound.enterMap("base:room08");
  const auto warnings = countWarnings();
  sound.playSound(1, 3);
  sound.playSound(1, 3);
  sound.playSound(0, 4);
  sound.playSound(0, 4);
  sound.playSound(4, 3);
  sound.playSound(4, 3);
  CHECK(*warnings == 3);

  sound.enterMap("base:twna01");
  sound.playSound(1, 3);
  sound.playSound(0, 4);
  CHECK(*warnings == 3);
}

namespace {

// A species bank (sound/vlall or sound/vball) that the given species use, as dwx writes used_by.
void addSpeciesBank(dwe::assets::MemoryFileSystem& memory, const std::string& folder, int value,
                    std::string_view users, bool fallback = false) {
  std::string meta = bankMeta(value) + "used_by:\n  types:\n" + std::string{users};
  if (fallback) {
    meta += "  fallback: \"every type outside 1-65\"\n";
  }
  memory.addFile("pack/sound/" + folder + "/bank_meta.yaml", meta);
  memory.addFile("pack/sound/" + folder + "/sample_001.wav", shortWav());
}

// The species banks, after whatever banks `addBanks` adds first, mounted.
dwe::assets::VirtualFileSystem
speciesPack(dwe::assets::MemoryFileSystem& memory,
            const std::function<void(dwe::assets::MemoryFileSystem&)>& addBanks) {
  if (addBanks) {
    addBanks(memory);
  }
  addSpeciesBank(memory, "vlall/001", 49, "  - {type: 3, id: \"agum\"}\n");
  addSpeciesBank(memory, "vlall/015", 7, "  - {type: 14, id: \"monz\"}\n", true);
  addSpeciesBank(memory, "vball/002", 50,
                 "  - {type: 3, id: \"agum\"}\n  - {type: 117, id: \"weag\"}\n");
  addSpeciesBank(memory, "vball/005", 51, "  - {type: 17, id: \"gabu\"}\n");
  return mountedPack(memory);
}

// The species banks and the session's sound on them.
struct SpeciesSoundRig {
  explicit SpeciesSoundRig(const std::function<void(dwe::assets::MemoryFileSystem&)>& addBanks = {})
      : files{speciesPack(memory, addBanks)} {}

  dwe::assets::MemoryFileSystem memory;
  dwe::assets::VirtualFileSystem files;
  dwe::audio::Audio audio{std::make_unique<dwe::audio::NullOutput>()};
  dwe::session::SessionSound sound{audio, files};
};

} // namespace

TEST_CASE("slots 3 and 4 hold the partner's species banks, 5 to 7 the last battle's enemies'") {
  SpeciesSoundRig rig;
  dwe::audio::Audio& audio = rig.audio;
  dwe::session::SessionSound& sound = rig.sound;
  std::string partner = "agum";
  sound.attachPartner([&partner] { return partner; });

  // sound.c: loadPartnerSounds: Agumon's voices (vlall 1) in slot 3, its own bank (vball 2) in 4.
  sound.playSound(3, 49);
  CHECK(audio.activeVoiceCount() == 1);
  sound.playSound(4, 50);
  CHECK(audio.activeVoiceCount() == 2);
  // A species no vlall entry names takes the fallback entry; it has no vball entry here.
  partner = "weag";
  sound.playSound(3, 7);
  CHECK(audio.activeVoiceCount() == 3);
  sound.playSound(4, 50);
  CHECK(audio.activeVoiceCount() == 4);

  // No battle yet: slots 5 to 7 are silent. A battle with two enemies fills 5 and 6.
  sound.playSound(5, 51);
  CHECK(audio.activeVoiceCount() == 4);
  const std::vector<std::string> enemies{"gabu", "agum"};
  sound.useEnemyBanks(enemies);
  sound.playSound(5, 51);
  sound.playSound(6, 50);
  sound.playSound(7, 50);
  CHECK(audio.activeVoiceCount() == 6);
  // They stay after the battle and across maps, and a battle with one enemy changes only slot 5.
  sound.enterMap("base:twna01");
  const std::vector<std::string> one{"agum"};
  sound.useEnemyBanks(one);
  sound.playSound(5, 50);
  sound.playSound(6, 50);
  CHECK(audio.activeVoiceCount() == 8);
}

TEST_CASE("slots 3 and 4 keep the old form's banks while the evolution scene holds them") {
  SpeciesSoundRig rig;
  dwe::audio::Audio& audio = rig.audio;
  dwe::session::SessionSound& sound = rig.sound;
  // The partner is the new form (Monzaemon here) from the scene's start.
  std::string partner = "monz";
  sound.attachPartner([&partner] { return partner; });
  sound.keepPartnerBank(3, "agum");
  sound.keepPartnerBank(4, "agum");

  // The burst clip's voice plays from the old form's vlall entry (evl.c: the new one reaches slot
  // 3 only at the swap); the new form's sound is not in it.
  sound.playSound(3, 49);
  CHECK(audio.activeVoiceCount() == 1);
  sound.playSound(3, 7);
  CHECK(audio.activeVoiceCount() == 1);
  // Slot 4 holds the old form's vball until getEvoSequenceState lets it go.
  sound.playSound(4, 50);
  CHECK(audio.activeVoiceCount() == 2);
  sound.keepPartnerBank(4, std::nullopt);
  sound.playSound(4, 50);
  CHECK(audio.activeVoiceCount() == 2);

  // The swap: slot 3 follows the partner again, the new form's voices.
  sound.keepPartnerBank(3, std::nullopt);
  sound.playSound(3, 49);
  CHECK(audio.activeVoiceCount() == 2);
  sound.playSound(3, 7);
  CHECK(audio.activeVoiceCount() == 3);
  // Other slots are not the partner's: nothing changes.
  sound.keepPartnerBank(5, "agum");
  sound.playSound(5, 50);
  CHECK(audio.activeVoiceCount() == 3);
}

TEST_CASE("a slot from 5 to 7 takes the vball entry of a species number") {
  SpeciesSoundRig rig;
  dwe::audio::Audio& audio = rig.audio;
  dwe::session::SessionSound& sound = rig.sound;
  // script_interp.c:1845: routine 51: readVBALLSection(5, 0x73); here number 17's entry.
  sound.useSpeciesBank(5, 17);
  sound.playSound(5, 51);
  CHECK(audio.activeVoiceCount() == 1);
  // A number no entry names leaves the slot silent; slot 4 is the partner's and stays out.
  sound.useSpeciesBank(5, 99);
  sound.playSound(5, 51);
  sound.useSpeciesBank(4, 17);
  sound.playSound(4, 51);
  CHECK(audio.activeVoiceCount() == 1);
}

TEST_CASE("a map the table did not have when it was read is looked up again") {
  SoundRig rig;
  dwe::session::SessionSound sound{rig.audio, rig.files};
  sound.enterMap("base:twna01");
  // A map editor adds a map (here: renames twna01, whose sound_id is 9) and the game reloads.
  const std::vector<std::byte> bytes =
      rig.files.read(dwe::assets::AssetId::parse("data/maps").value()).value();
  std::string maps(reinterpret_cast<const char*>(bytes.data()), bytes.size());
  const std::string_view old = "\"base:twna01\"";
  maps.replace(maps.find(old), old.size(), "\"base:twna02\"");
  rig.memory.addFile("pack/data/maps.yaml", maps);
  sound.enterMap("base:twna02");
  sound.playSound(8, 5);
  CHECK(rig.audio.activeVoiceCount() == 1);
}

namespace {

// The sample species' own sound file, an Ogg Opus one.
std::vector<std::byte> sampleOgg() {
  const dwe::assets::DiskFileSystem disk;
  return disk
      .readFile(std::filesystem::path{DWE_SPECIES_EXAMPLES} / "sample.pebblemon/sounds/happy.ogg")
      .value();
}

// An installed species' own bank, as its pack gives it (species::speciesSoundBank).
void addInstalledBank(dwe::assets::MemoryFileSystem& memory, std::string_view folder,
                      const std::vector<dwe::species::SpeciesSoundFile>& files,
                      const std::optional<std::string>& like) {
  memory.addFile(std::format("pack/digimon/{}/bank_meta.yaml", folder),
                 dwe::species::speciesSoundBank(files, like));
  for (const dwe::species::SpeciesSoundFile& file : files) {
    memory.addFile(std::format("pack/digimon/{}/{}", folder, file.file), sampleOgg());
  }
}

} // namespace

TEST_CASE("an installed species plays its own sounds, then the base species it is like, then the "
          "generic ones") {
  SpeciesSoundRig rig{[](dwe::assets::MemoryFileSystem& memory) {
    addSpeciesBank(memory, "vball/014", 53, "  - {type: 14, id: \"monz\"}\n");
    addBank(memory, "sl", 16);
    addInstalledBank(memory, "rivarux/pteromon",
                     {{.key = "complain", .file = "sounds/complain.ogg", .rate = 48000},
                      {.key = "step", .file = "step.ogg", .rate = 48000}},
                     "agum");
    addInstalledBank(memory, "rivarux/fluffymon", {}, "agum");
  }};
  dwe::audio::Audio& audio = rig.audio;
  dwe::session::SessionSound& sound = rig.sound;
  std::string partner = "rivarux:pteromon";
  sound.attachPartner([&partner] { return partner; });
  std::size_t played = 0;
  const auto plays = [&](std::int64_t slot, std::int64_t value) {
    sound.playSound(slot, value);
    const bool more = audio.activeVoiceCount() > played;
    played = audio.activeVoiceCount();
    return more;
  };

  // Its own complain and step; agum's happy and vball sound; the fallback voice; the body bank of
  // the species the fallback voice names (monz); eat, which it lacks, from the second system bank.
  CHECK(plays(3, 52));
  CHECK(plays(3, 49));
  CHECK(plays(3, 7));
  CHECK(plays(4, 96));
  CHECK(plays(4, 50));
  CHECK(plays(4, 53));
  CHECK_FALSE(plays(4, 51));
  // As an enemy and as a co-op ally it plays from its own banks too.
  const std::vector<std::string> pteromon{"rivarux:pteromon"};
  sound.useEnemyBanks(pteromon);
  sound.useAllyBanks(pteromon);
  CHECK(plays(5, 96));
  CHECK(plays(dwe::session::FirstAllySoundSlot, 50));

  // `like` alone: agum's sounds and the generic ones, nothing of its own.
  partner = "rivarux:fluffymon";
  CHECK(plays(3, 49));
  CHECK_FALSE(plays(3, 52));
  // No sounds at all: the generic ones, and the second system bank's step.
  partner = "rivarux:plainmon";
  CHECK(plays(3, 7));
  CHECK(plays(4, 53));
  CHECK(plays(4, 96));
  CHECK_FALSE(plays(4, 50));
  // A base species keeps the original's banks: no generic body bank.
  partner = "gabu";
  CHECK_FALSE(plays(4, 53));
  CHECK(plays(4, 51));
}
