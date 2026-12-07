#include <AssetsSpeciesSounds.hpp>
#include <PartnerClipFallbacks.hpp>

#include <algorithm>
#include <array>
#include <map>
#include <optional>
#include <string_view>
#include <vector>

namespace dwe::app {
namespace {

constexpr std::string_view IdleAnimation = "idle";
constexpr std::uint32_t IdleClip = 0;
// battle_main.c: BTL_setupQueuedMove: a technique's clip is 46 plus its slot in the move row.
constexpr std::uint32_t FirstTechniqueClip = 46;
constexpr std::uint32_t TechniqueSlots = 16;

struct Nearest {
  std::string_view animation;
  std::string_view nearest;
};

// The original's hurt, hungry, toilet, sleepy and tired gestures are its tired idle on nearly
// every partner form.
constexpr std::array<Nearest, 7> NearestAnimations{{
    {"walk_tired", "walk"},
    {"run", "walk"},
    {"hurt", "idle_tired"},
    {"hungry", "idle_tired"},
    {"toilet", "idle_tired"},
    {"sleepy", "idle_tired"},
    {"tired", "idle_tired"},
}};

struct ClipVoice {
  std::uint32_t clip = 0;
  std::array<std::string_view, 2> sounds{};
};

// The species sounds each of the original's partner clips plays, by the clip's id; the walks keep
// their own steps.
constexpr std::array<ClipVoice, 15> ClipVoices{{
    {.clip = 5, .sounds = {"happy"}},
    {.clip = 7, .sounds = {"scolded", "complain"}},
    {.clip = 8, .sounds = {"eat"}},
    {.clip = 9, .sounds = {"sleep"}},
    {.clip = 10, .sounds = {"complain", "poop"}},
    {.clip = 11, .sounds = {"happy", "cry"}},
    {.clip = 12, .sounds = {"scolded"}},
    {.clip = 13, .sounds = {"refuse"}},
    {.clip = 15, .sounds = {"complain"}},
    {.clip = 16, .sounds = {"complain"}},
    {.clip = 17, .sounds = {"sleep"}},
    {.clip = 40, .sounds = {"attack", "hit"}},
    {.clip = 41, .sounds = {"hit"}},
    {.clip = 42, .sounds = {"happy", "cry"}},
    {.clip = 43, .sounds = {"charge", "fall"}},
}};

} // namespace

void markStandInSounds(assets::ModelData& model, std::span<const std::uint32_t> standIns) {
  for (const std::uint32_t id : standIns) {
    const auto voice = std::ranges::find(ClipVoices, id, &ClipVoice::clip);
    const auto clip = std::ranges::find(model.clips, std::optional{id}, &assets::AnimationClip::id);
    if (voice == ClipVoices.end() || clip == model.clips.end()) {
      continue;
    }
    for (const std::string_view key : voice->sounds) {
      const assets::SpeciesSoundEvent* event = assets::findSpeciesSoundEvent(key);
      if (event == nullptr) {
        continue;
      }
      const assets::ClipSound sound{.tick = 0, .bank = event->slot, .sound = event->value};
      const auto same = [&](const assets::ClipSound& own) {
        return own.bank == sound.bank && own.sound == sound.sound;
      };
      if (std::ranges::none_of(clip->sounds, same)) {
        clip->sounds.insert(clip->sounds.begin(), sound);
      }
    }
  }
}

const std::vector<SceneClipStandIn>& sceneClipStandIns() {
  static const std::vector<SceneClipStandIn> StandIns = [] {
    std::vector<SceneClipStandIn> list{
        {.clip = 8, .nearest = {}, .once = true},
        {.clip = 9, .nearest = {1}, .once = true},
        {.clip = 10, .nearest = {1}, .once = true},
        {.clip = 11, .nearest = {5}, .once = true},
        {.clip = 12, .nearest = {7, 1}, .once = true},
        {.clip = 13, .nearest = {7}, .once = true},
        {.clip = 22, .nearest = {}, .once = true},
        {.clip = 25, .nearest = {12, 7, 1}, .once = false},
        {.clip = 27, .nearest = {}, .once = false},
        {.clip = 28, .nearest = {11, 5}, .once = true},
        {.clip = 33, .nearest = {}, .once = false},
        {.clip = 34, .nearest = {1}, .once = false},
        {.clip = 35, .nearest = {3, 2}, .once = false},
        {.clip = 36, .nearest = {4, 2}, .once = false},
        {.clip = 37, .nearest = {}, .once = true},
        {.clip = 40, .nearest = {1}, .once = true},
        {.clip = 41, .nearest = {40, 1}, .once = true},
        {.clip = 42, .nearest = {11, 5}, .once = true},
        {.clip = 43, .nearest = {1}, .once = true},
        {.clip = 44, .nearest = {}, .once = true},
        {.clip = FirstTechniqueClip, .nearest = {}, .once = true},
    };
    for (std::uint32_t clip = FirstTechniqueClip + 1; clip < FirstTechniqueClip + TechniqueSlots;
         ++clip) {
      list.push_back({.clip = clip, .nearest = {FirstTechniqueClip}, .once = true});
    }
    return list;
  }();
  return StandIns;
}

std::vector<std::uint32_t> addSceneClipStandIns(assets::ModelData& model) {
  std::vector<std::uint32_t> added;
  if (model.findClip(IdleClip) == nullptr) {
    return added;
  }
  std::map<std::uint32_t, std::uint32_t> copies;
  for (const SceneClipStandIn& standIn : sceneClipStandIns()) {
    if (model.findClip(standIn.clip) != nullptr) {
      continue;
    }
    const auto own = std::ranges::find_if(
        standIn.nearest, [&](std::uint32_t clip) { return model.findClip(clip) != nullptr; });
    copies.emplace(standIn.clip, own == standIn.nearest.end() ? IdleClip : *own);
  }
  added = assets::addClipStandIns(model, copies);
  for (const SceneClipStandIn& standIn : sceneClipStandIns()) {
    if (!standIn.once || !std::ranges::contains(added, standIn.clip)) {
      continue;
    }
    const auto clip =
        std::ranges::find(model.clips, std::optional{standIn.clip}, &assets::AnimationClip::id);
    clip->endsInLoop = false;
    clip->repeat.reset();
  }
  return added;
}

std::map<std::uint32_t, std::uint32_t>
partnerClipFallbacks(const assets::CharacterModel& character,
                     const std::function<bool(std::uint32_t)>& hasClip) {
  std::map<std::uint32_t, std::uint32_t> fallbacks;
  const std::optional<std::uint32_t> idle = character.clipOf(IdleAnimation);
  if (!idle || !hasClip(*idle)) {
    return fallbacks;
  }
  const auto nearestOf = [&](std::string_view animation) {
    const auto found = std::ranges::find(NearestAnimations, animation, &Nearest::animation);
    if (found == NearestAnimations.end()) {
      return *idle;
    }
    const std::optional<std::uint32_t> nearest = character.clipOf(found->nearest);
    return nearest && hasClip(*nearest) ? *nearest : *idle;
  };
  for (const auto& [name, clip] : character.animations) {
    if (!hasClip(clip)) {
      fallbacks.insert_or_assign(clip, nearestOf(name));
    }
  }
  return fallbacks;
}

} // namespace dwe::app
