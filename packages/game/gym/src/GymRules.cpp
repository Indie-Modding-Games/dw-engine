#include <CoreYaml.hpp>
#include <GymRules.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "rules/GymYamlReaders.hpp"

namespace dwe::game::gym {
namespace {

using yaml::integerOf;
using yaml::readDetail;
using yaml::readIntegers;
using yaml::readLearning;
using yaml::readOptionalFlag;
using yaml::readPoint;
using yaml::readPositive;
using yaml::readSpeciesAnimation;

// The kinds of choreography, by the key that holds each.
constexpr std::array<std::string_view, 9> CourseKinds{
    "hp",           "mp",       "offense", "defense", "speed", "brain", "defense_pulse",
    "defense_drop", "treadmill"};

using assets::YamlReader;
using core::YamlNode;

constexpr std::string_view SectionWhat = "the gym section";

void readPunches(YamlReader& reader, const YamlNode& node, GymRules& rules) {
  if (!reader.expectKeys(node, "the punches", {"default", "by_species"})) {
    return;
  }
  rules.defaultPunch = readSpeciesAnimation(reader, reader.field(node, "default"));
  const YamlNode& bySpecies = reader.field(node, "by_species");
  if (!bySpecies.isMapping()) {
    reader.fail(bySpecies, "the punches by species must be a mapping");
    return;
  }
  for (const core::YamlEntry& entry : bySpecies.entries()) {
    rules.punches.emplace_back(entry.key, readSpeciesAnimation(reader, entry.value));
  }
}

// The site's map, place and practice belong to each of its courses.
struct Site {
  std::string map;
  std::string place;
  bool countsPractice = true;
  const BrainLearning* learning = nullptr;
};

CourseRules readCourse(YamlReader& reader, const YamlNode& node, const Site& site) {
  CourseRules course;
  course.map = site.map;
  course.place = site.place;
  course.countsPractice = site.countsPractice;
  if (!reader.expectKeys(node, "a gym course",
                         {"id", "choice", "spot", "camera_speed", "cycle_frames", "rest_frames",
                          "sounds", "animations", "slot_symbol"},
                         {"gains", "machine", "hp", "mp", "offense", "defense", "speed", "brain",
                          "defense_pulse", "defense_drop", "treadmill"})) {
    return course;
  }
  course.id = reader.text(reader.field(node, "id"));
  course.choice = integerOf(reader, node, "choice");
  const YamlNode* gains = node.find("gains");
  course.gains = gains != nullptr ? reader.text(*gains) : course.id;
  course.spot = readPoint(reader, reader.field(node, "spot"));
  course.cameraSpeed = integerOf(reader, node, "camera_speed");
  course.cycleFrames = readPositive(reader, reader.field(node, "cycle_frames"));
  course.restFrames = integerOf(reader, node, "rest_frames");
  course.slotSymbol = integerOf(reader, node, "slot_symbol");
  if (const YamlNode* machine = node.find("machine"); machine != nullptr) {
    course.machine = readPoint(reader, *machine);
  }
  const YamlNode& sounds = reader.field(node, "sounds");
  if (reader.expectKeys(sounds, "the course's sounds", {"end"}, {"start"})) {
    course.startSound = reader.optionalInteger<std::int32_t>(sounds, "start");
    course.endSound = integerOf(reader, sounds, "end");
  }
  const YamlNode& animations = reader.field(node, "animations");
  if (reader.expectKeys(animations, "the course's animations", {"walk", "done"})) {
    course.walkAnimation = integerOf(reader, animations, "walk");
    course.doneAnimation = integerOf(reader, animations, "done");
  }
  // One kind of choreography, and only one.
  std::string_view kind;
  std::int32_t kinds = 0;
  for (const std::string_view candidate : CourseKinds) {
    if (node.find(candidate) != nullptr) {
      kind = candidate;
      ++kinds;
    }
  }
  if (reader.ok() && kinds != 1) {
    reader.fail(node, "a course has one choreography: hp, mp, offense, defense, speed, brain, "
                      "defense_pulse, defense_drop or treadmill");
  }
  if (reader.ok()) {
    course.detail = readDetail(reader, node, kind, *site.learning);
  }
  return course;
}

void readSite(YamlReader& reader, const YamlNode& node, const BrainLearning& learning,
              std::vector<CourseRules>& courses) {
  if (!reader.expectKeys(node, "a training site", {"map", "place", "courses"},
                         {"counts_practice"})) {
    return;
  }
  const Site site{.map = reader.text(reader.field(node, "map")),
                  .place = reader.text(reader.field(node, "place")),
                  .countsPractice = readOptionalFlag(reader, node, "counts_practice", true),
                  .learning = &learning};
  const std::size_t first = courses.size();
  for (const YamlNode& course : reader.sequence(reader.field(node, "courses"), "the courses")) {
    CourseRules read = readCourse(reader, course, site);
    for (std::size_t other = first; reader.ok() && other < courses.size(); ++other) {
      if (courses[other].id == read.id || courses[other].choice == read.choice) {
        reader.fail(course, "a site's courses need their own id and choice");
      }
    }
    courses.push_back(std::move(read));
  }
}

CountRules readCount(YamlReader& reader, const YamlNode& node) {
  if (!reader.expectKeys(node, "the stats count",
                         {"delay_frames", "sound_slot", "sound", "hp_mp_max", "stat_max"},
                         {"points_per_frame"})) {
    return {};
  }
  const std::int32_t pointsPerFrame =
      reader.optionalInteger<std::int32_t>(node, "points_per_frame").value_or(1);
  return {.delayFrames = reader.integer<std::int32_t>(reader.field(node, "delay_frames")),
          .soundSlot = reader.integer<std::int32_t>(reader.field(node, "sound_slot")),
          .sound = reader.integer<std::int32_t>(reader.field(node, "sound")),
          .hpMpMax = reader.integer<std::int32_t>(reader.field(node, "hp_mp_max")),
          .statMax = reader.integer<std::int32_t>(reader.field(node, "stat_max")),
          .pointsPerFrame = std::max(pointsPerFrame, 1)};
}

SlotRules readSlots(YamlReader& reader, const YamlNode& node) {
  SlotRules slots;
  if (!reader.expectKeys(node, "the roulette",
                         {"reels", "assist_by_roll", "jackpot_symbol", "spin_speed", "cell_pixels",
                          "settle_pixels", "result_frames", "payouts", "sounds"})) {
    return slots;
  }
  for (const YamlNode& reel : reader.sequence(reader.field(node, "reels"), "the reels", 3)) {
    slots.reels.push_back(readIntegers(reader, reel, "a reel's symbols"));
  }
  if (reader.ok() &&
      (slots.reels.front().empty() || std::ranges::any_of(slots.reels, [&](const auto& reel) {
         return reel.size() != slots.reels.front().size();
       }))) {
    reader.fail(node, "the reels need the same number of symbols, at least one");
  }
  slots.assistByRoll =
      readIntegers(reader, reader.field(node, "assist_by_roll"), "the assists by roll");
  if (reader.ok() && (slots.assistByRoll.empty() ||
                      std::ranges::any_of(slots.assistByRoll, [](std::int32_t assist) {
                        return assist < 0 || assist > 2;
                      }))) {
    reader.fail(node, "the assists by roll are 0, 1 or 2, at least one");
  }
  slots.jackpotSymbol = integerOf(reader, node, "jackpot_symbol");
  slots.spinSpeed = readPositive(reader, reader.field(node, "spin_speed"));
  slots.cellPixels = readPositive(reader, reader.field(node, "cell_pixels"));
  slots.settlePixels = integerOf(reader, node, "settle_pixels");
  slots.resultFrames = integerOf(reader, node, "result_frames");
  const YamlNode& payouts = reader.field(node, "payouts");
  if (reader.expectKeys(payouts, "the roulette's payouts",
                        {"jackpot", "own_symbol", "triple", "miss"})) {
    slots.payouts = {.jackpot = integerOf(reader, payouts, "jackpot"),
                     .ownSymbol = integerOf(reader, payouts, "own_symbol"),
                     .triple = integerOf(reader, payouts, "triple"),
                     .miss = integerOf(reader, payouts, "miss")};
  }
  const YamlNode& sounds = reader.field(node, "sounds");
  if (reader.expectKeys(sounds, "the roulette's sounds",
                        {"start", "press", "stop", "jackpot", "triple", "miss"})) {
    slots.sounds = {.start = integerOf(reader, sounds, "start"),
                    .press = integerOf(reader, sounds, "press"),
                    .stop = integerOf(reader, sounds, "stop"),
                    .jackpot = integerOf(reader, sounds, "jackpot"),
                    .triple = integerOf(reader, sounds, "triple"),
                    .miss = integerOf(reader, sounds, "miss")};
  }
  return slots;
}

} // namespace

const SpeciesAnimation& GymRules::punchOf(std::string_view species) const {
  const auto found =
      std::ranges::find(punches, species, &std::pair<std::string, SpeciesAnimation>::first);
  return found == punches.end() ? defaultPunch : found->second;
}

const CourseRules* GymRules::findCourse(std::string_view map, std::string_view id) const {
  const auto found = std::ranges::find_if(
      courses, [&](const CourseRules& course) { return course.map == map && course.id == id; });
  return found == courses.end() ? nullptr : &*found;
}

const CourseRules* GymRules::courseOfChoice(std::string_view map, std::int64_t choice) const {
  const auto found = std::ranges::find_if(courses, [&](const CourseRules& course) {
    return course.map == map && course.choice == choice;
  });
  return found == courses.end() ? nullptr : &*found;
}

bool GymRules::hasMap(std::string_view map) const {
  return std::ranges::contains(courses, map, &CourseRules::map);
}

core::Result<GymRules> readGymRules(const ruleset::Section& section) {
  YamlReader reader;
  GymRules rules;
  const YamlNode& node = section.node;
  if (!reader.expectKeys(node, SectionWhat,
                         {"course_variable", "slot_variable", "manual_item", "sound_slot",
                          "cloud_scatter", "watch_animation", "count", "slots", "punches",
                          "brain_learning", "sites"})) {
    return std::unexpected{reader.error(section.file)};
  }
  rules.courseVariable = reader.integer<std::int32_t>(reader.field(node, "course_variable"));
  rules.slotVariable = reader.integer<std::int32_t>(reader.field(node, "slot_variable"));
  rules.manualItem = reader.text(reader.field(node, "manual_item"));
  rules.soundSlot = reader.integer<std::int32_t>(reader.field(node, "sound_slot"));
  rules.cloudScatter = readPositive(reader, reader.field(node, "cloud_scatter"));
  rules.watchAnimation = reader.integer<std::int32_t>(reader.field(node, "watch_animation"));
  rules.count = readCount(reader, reader.field(node, "count"));
  rules.slots = readSlots(reader, reader.field(node, "slots"));
  rules.slots.soundSlot = rules.soundSlot;
  readPunches(reader, reader.field(node, "punches"), rules);
  // trn_reward.c: TRN_awardBrainsTrainingGains: every brains course teaches the same way.
  const BrainLearning learning = readLearning(reader, reader.field(node, "brain_learning"));
  for (const YamlNode& site : reader.sequence(reader.field(node, "sites"), "the sites")) {
    readSite(reader, site, learning, rules.courses);
  }
  return reader.finish(std::move(rules), section.file);
}

core::Result<GymRules> readGymRules(const ruleset::Ruleset& ruleset) {
  const ruleset::Section* section = ruleset.section(GymSectionName);
  if (section == nullptr) {
    return GymRules{};
  }
  return readGymRules(*section);
}

ruleset::SectionCheck gymSectionCheck() {
  return [](const ruleset::Section& section) -> core::Result<void> {
    return readGymRules(section).transform([](const GymRules& /*rules*/) {});
  };
}

} // namespace dwe::game::gym
