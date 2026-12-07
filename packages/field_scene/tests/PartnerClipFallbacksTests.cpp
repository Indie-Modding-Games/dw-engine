#include <PartnerClipFallbacks.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <format>
#include <set>
#include <string_view>
#include <vector>

namespace {

// The partner's animations as models/partner.yaml names them.
dwe::assets::CharacterModel partnerCharacter() {
  const auto model = dwe::assets::AssetId::parse("models/test");
  REQUIRE(model.has_value());
  return {.model = *model,
          .animations = {{"idle", 0},
                         {"idle_tired", 1},
                         {"walk", 2},
                         {"walk_tired", 3},
                         {"run", 4},
                         {"happy", 5},
                         {"unhappy", 7},
                         {"hurt", 14},
                         {"hungry", 15},
                         {"toilet", 16},
                         {"sleepy", 17},
                         {"tired", 18},
                         {"sulking", 19}}};
}

// A clip of an installed species' model: 20 ticks that loop forever.
dwe::assets::AnimationClip loopingClip(std::uint32_t id) {
  dwe::assets::AnimationClip clip;
  clip.name = std::format("anim_{:02}", id);
  clip.id = id;
  clip.duration = 1.0F;
  clip.ticksPerSecond = 20;
  clip.tickCount = 20;
  clip.frameCount = 20;
  clip.endsInLoop = true;
  clip.repeat = dwe::assets::ClipRepeat{.start = 0.0F, .end = 1.0F, .gap = 0.0F};
  return clip;
}

dwe::assets::ModelData modelWith(std::initializer_list<std::uint32_t> clips) {
  dwe::assets::ModelData model;
  for (const std::uint32_t clip : clips) {
    model.clips.push_back(loopingClip(clip));
  }
  return model;
}

const dwe::assets::AnimationClip& clipOf(const dwe::assets::ModelData& model, std::uint32_t id) {
  const dwe::assets::AnimationClip* clip = model.findClip(id);
  REQUIRE(clip != nullptr);
  return *clip;
}

bool copies(const dwe::assets::ModelData& model, std::uint32_t id, std::uint32_t source) {
  return clipOf(model, id).name == std::format("anim_{:02} as {}", source, id);
}

bool once(const dwe::assets::ModelData& model, std::uint32_t id) {
  const dwe::assets::AnimationClip& clip = clipOf(model, id);
  return !clip.endsInLoop && !clip.repeat;
}

} // namespace

TEST_CASE("an installed species' five clips stand in for the field gestures it lacks") {
  const dwe::assets::CharacterModel character = partnerCharacter();
  const std::set<std::uint32_t> clips{0, 1, 2, 3, 4};
  const auto has = [&](std::uint32_t clip) { return clips.contains(clip); };
  const auto fallbacks = dwe::app::partnerClipFallbacks(character, has);
  CHECK(fallbacks.size() == 8);
  CHECK(fallbacks.at(14) == 1);
  CHECK(fallbacks.at(17) == 1);
  CHECK(fallbacks.at(18) == 1);
  CHECK(fallbacks.at(5) == 0);
  CHECK(fallbacks.at(7) == 0);
  CHECK(fallbacks.at(15) == 1);
  CHECK(fallbacks.at(16) == 1);
  CHECK(fallbacks.at(19) == 0);
}

TEST_CASE("a partner model without some field clips plays the nearest it has") {
  const dwe::assets::CharacterModel character = partnerCharacter();
  // An enemy's model: the idle, the walk and the run, and battle clips.
  std::set<std::uint32_t> clips{0, 2, 4, 19, 33};
  const auto has = [&](std::uint32_t clip) { return clips.contains(clip); };
  auto fallbacks = dwe::app::partnerClipFallbacks(character, has);
  CHECK(fallbacks.size() == 9);
  CHECK(fallbacks.at(1) == 0);
  CHECK(fallbacks.at(3) == 2);
  CHECK(fallbacks.at(18) == 0);
  CHECK(fallbacks.at(14) == 0);

  // A character's model with no walk: the moving ones stand idle.
  clips = {0, 29};
  fallbacks = dwe::app::partnerClipFallbacks(character, has);
  CHECK(fallbacks.at(2) == 0);
  CHECK(fallbacks.at(3) == 0);
  CHECK(fallbacks.at(4) == 0);
  CHECK(fallbacks.at(1) == 0);

  // A partner form has them all; a model without an idle gets none (and is refused).
  clips = {0, 1, 2, 3, 4, 5, 7, 14, 15, 16, 17, 18, 19};
  CHECK(dwe::app::partnerClipFallbacks(character, has).empty());
  clips = {2, 4};
  CHECK(dwe::app::partnerClipFallbacks(character, has).empty());
}

TEST_CASE("an installed species' five clips stand in for every scene clip, the nearest first") {
  dwe::assets::ModelData model = modelWith({0, 1, 2, 3, 4});
  const std::vector<std::uint32_t> added = dwe::app::addSceneClipStandIns(model);
  CHECK(added.size() == dwe::app::sceneClipStandIns().size());
  CHECK(std::ranges::is_sorted(added));
  // The battle walks keep moving and looping; the weak stance is the tired idle.
  CHECK(copies(model, 36, 4));
  CHECK(copies(model, 35, 3));
  CHECK(copies(model, 34, 1));
  CHECK(copies(model, 33, 0));
  CHECK_FALSE(once(model, 36));
  CHECK_FALSE(once(model, 33));
  // What ends in the original plays one pass: lying down, the toilet and a fall slump.
  CHECK(copies(model, 9, 1));
  CHECK(copies(model, 10, 1));
  CHECK(copies(model, 43, 1));
  CHECK(copies(model, 40, 1));
  CHECK(copies(model, 41, 1));
  CHECK(once(model, 9));
  CHECK(once(model, 43));
  CHECK(copies(model, 8, 0));
  CHECK(copies(model, 42, 0));
  CHECK(copies(model, 46, 0));
  CHECK(copies(model, 61, 0));
  CHECK(once(model, 42));
  CHECK(once(model, 61));
  CHECK(model.findClip(62) == nullptr);
  CHECK(model.findClip(6) == nullptr);
}

TEST_CASE("an installed species' own extra clips stand in before its idle") {
  dwe::assets::ModelData model = modelWith({0, 1, 2, 3, 4, 5, 7, 33, 46});
  const std::vector<std::uint32_t> added = dwe::app::addSceneClipStandIns(model);
  CHECK_FALSE(std::ranges::contains(added, 33U));
  CHECK_FALSE(std::ranges::contains(added, 46U));
  CHECK(clipOf(model, 33).name == "anim_33");
  CHECK(copies(model, 11, 5));
  CHECK(copies(model, 42, 5));
  CHECK(copies(model, 12, 7));
  CHECK(copies(model, 25, 7));
  CHECK(copies(model, 47, 46));
  CHECK(copies(model, 61, 46));

  dwe::assets::ModelData idleless = modelWith({2, 4});
  CHECK(dwe::app::addSceneClipStandIns(idleless).empty());
}

TEST_CASE("a stand-in carries the sounds of the clip it stands in for, not twice") {
  using dwe::assets::ClipSound;
  dwe::assets::ModelData model = modelWith({0, 1, 2, 3, 4, 5});
  const ClipSound step{.tick = 3, .bank = 4, .sound = 96};
  const ClipSound happy{.tick = 7, .bank = 3, .sound = 49};
  model.clips[4].sounds = {step};
  model.clips[5].sounds = {happy};
  std::vector<std::uint32_t> added = dwe::app::addSceneClipStandIns(model);
  added.push_back(99);
  dwe::app::markStandInSounds(model, added);

  CHECK(clipOf(model, 11).sounds ==
        std::vector{ClipSound{.tick = 0, .bank = 4, .sound = 53}, happy});
  CHECK(clipOf(model, 43).sounds == std::vector{ClipSound{.tick = 0, .bank = 4, .sound = 99},
                                                ClipSound{.tick = 0, .bank = 4, .sound = 54}});
  CHECK(clipOf(model, 13).sounds == std::vector{ClipSound{.tick = 0, .bank = 3, .sound = 51}});
  CHECK(clipOf(model, 36).sounds == std::vector{step});
  CHECK(clipOf(model, 33).sounds.empty());
  CHECK(clipOf(model, 5).sounds == std::vector{happy});
}
