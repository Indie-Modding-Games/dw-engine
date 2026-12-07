#include <SoundBank.hpp>
#include <SpeciesFolder.hpp>
#include <SpeciesLoadReport.hpp>
#include <SpeciesSounds.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>

#include "SpeciesMount.hpp"

namespace dwe::species {

namespace {

using test_support::TempFolder;

// The sample species' own sound: a short Ogg Opus file, recorded at 48 kHz.
std::string sampleSound() {
  std::ifstream file{std::filesystem::path{DWE_SPECIES_EXAMPLES} /
                         "sample.pebblemon/sounds/happy.ogg",
                     std::ios::binary};
  return {std::istreambuf_iterator<char>{file}, {}};
}

constexpr std::string_view Sounds = R"(sounds:
  like: species_a
  happy: sounds/happy.ogg
  step: step.ogg
  cry: sounds/cry.ogg
  attack: sounds/broken.ogg
)";

void writeSoundSpecies(const TempFolder& root) {
  test::writeSpecies(root, "sample.pebble", {}, Sounds);
  root.write("sample.pebble/sounds/happy.ogg", sampleSound());
  root.write("sample.pebble/step.ogg", sampleSound());
  root.write("sample.pebble/sounds/broken.ogg", "OggS but no Opus stream");
}

} // namespace

TEST_CASE("a species' sounds read: its files by key, the base species it is like, and what is "
          "left out") {
  const TempFolder root;
  writeSoundSpecies(root);
  const assets::DiskFileSystem disk;
  const auto folder = SpeciesFolder::read(disk, root.path() / "sample.pebble");
  REQUIRE_MESSAGE(folder, folder.error().message);
  const SpeciesSounds& sounds = folder->definition().sounds;
  CHECK(sounds.like == "species_a");
  CHECK(sounds.files.size() == 4);
  CHECK(folder->sounds().files ==
        std::vector<SpeciesSoundFile>{{.key = "happy", .file = "sounds/happy.ogg", .rate = 48000},
                                      {.key = "step", .file = "step.ogg", .rate = 48000}});
  REQUIRE(folder->sounds().problems.size() == 2);
  CHECK(folder->sounds().problems[0].key == "attack");
  CHECK(folder->sounds().problems[0].why.find("does not decode") != std::string::npos);
  CHECK(folder->sounds().problems[1].key == "cry");
  CHECK(folder->sounds().problems[1].why.find("not in the folder") != std::string::npos);

  const auto tooLong = checkSpeciesSounds(disk, root.path() / "sample.pebble", folder->files(),
                                          sounds, {.maxSeconds = 0.1});
  CHECK(tooLong.files.empty());
  CHECK(tooLong.problems[2].why.find("more than 0.1 s") != std::string::npos);
}

TEST_CASE("an unknown sound key, or a like that is no base species, does not read") {
  for (const std::string_view sounds :
       {"sounds: {stomp: a.ogg}\n", "sounds: {like: other.leaf}\n", "sounds: [a.ogg]\n"}) {
    const TempFolder root;
    test::writeSpecies(root, "sample.pebble", {}, sounds);
    const assets::DiskFileSystem disk;
    const auto folder = SpeciesFolder::read(disk, root.path() / "sample.pebble");
    CAPTURE(sounds);
    REQUIRE_FALSE(folder);
    CHECK(folder.error().message.find("sounds") != std::string::npos);
  }
}

TEST_CASE("a species' own sounds become a bank that plays each file at its own pitch") {
  const std::vector<SpeciesSoundFile> files{
      {.key = "happy", .file = "sounds/happy.ogg", .rate = 48000},
      {.key = "step", .file = "step.ogg", .rate = 22050}};
  const std::string yaml = speciesSoundBank(files, std::string{"piyo"});
  CHECK(yaml.find("like: \"piyo\"") != std::string::npos);
  const auto bank = assets::readSoundBank(yaml);
  REQUIRE_MESSAGE(bank, bank.error().message);
  REQUIRE(bank->sound(49) != nullptr);
  REQUIRE(bank->sound(96) != nullptr);
  CHECK(bank->sound(53) == nullptr);
  CHECK(bank->samples[0].file == "sounds/happy.ogg");
  CHECK(bank->samples[1].rate == 22050);
  // 22050 Hz is an octave under the chip's 44100: 12 semitones over the note.
  const assets::SoundBankTone& step = bank->programs[0].tones[1];
  CHECK(step.root == bank->sound(96)->note + 12);
  CHECK(step.fineTune == 0);
  // 48000 Hz: 23 sixteenths of a semitone over it.
  const assets::SoundBankTone& happy = bank->programs[0].tones[0];
  CHECK((bank->sound(49)->note - happy.root) * 16 + (happy.fineTune >> 3) == 23);

  CHECK(assets::readSoundBank(speciesSoundBank({}, std::nullopt)).has_value());
}

TEST_CASE("an installed species' sounds mount as a bank in its folder, and the load report notes "
          "what it left out") {
  const TempFolder folder;
  writeSoundSpecies(folder);
  test::writeSpecies(folder, "other.leaf", {}, "sounds: {like: missing_one}\n");
  const test::SpeciesMount mount{folder};
  REQUIRE_MESSAGE(mount.files, mount.error);
  const std::string bank = test::textAsset(*mount.files, "digimon/sample/pebble/bank_meta");
  CHECK(bank.find("sounds/happy.ogg") != std::string::npos);
  CHECK(bank.find("broken") == std::string::npos);
  CHECK(mount.files->resolve(*assets::AssetId::parse("digimon/sample/pebble/sounds/happy")) !=
        nullptr);
  CHECK(test::textAsset(*mount.files, "digimon/other/leaf/bank_meta").find("missing_one") !=
        std::string::npos);

  const std::vector<CatalogNote> notes = speciesLoadNotes(*mount.packs, *mount.files);
  const auto noted = [&](std::string_view what) {
    return std::ranges::any_of(notes, [&](const CatalogNote& note) {
      return note.kind == CatalogNoteKind::Sound && note.what == what;
    });
  };
  CHECK(noted("sample:pebble sound attack"));
  CHECK(noted("sample:pebble sound cry"));
  CHECK(noted("other:leaf sounds"));
  CHECK_FALSE(noted("sample:pebble sounds"));
}

} // namespace dwe::species
