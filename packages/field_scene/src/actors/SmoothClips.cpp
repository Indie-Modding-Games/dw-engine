#include "actors/SmoothClips.hpp"

#include <AnimationClipSampling.hpp>
#include <CoreLog.hpp>
#include <Field.hpp>
#include <FieldActor.hpp>
#include <PolishPack.hpp>
#include <SceneWorld.hpp>
#include <VirtualFileSystem.hpp>

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <memory>
#include <string_view>
#include <system_error>
#include <utility>

#include "actors/SpeciesModelPath.hpp"
#include "scene/FieldCore.hpp"

namespace dwe::app {

namespace {

using Lean = std::vector<glm::vec3>;

// The way back takes the last ticks of the clip, no more than a third of it.
constexpr std::size_t HomeTicks = 8;
constexpr std::size_t HomeShare = 3;
// A clip played once whose root goes further than this from the rules', in heights of the body,
// slides on its way back: it keeps its own root.
constexpr float MaxLean = 0.15F;
constexpr std::uint32_t StandClip = 0;

float heightOf(const assets::ModelData& model) {
  const animation::PoseBox box = animation::poseBox(model, model.findClip(StandClip));
  return box.high.y - box.low.y;
}

// Brings the lean softly to zero at frame `end`, over the frames before it.
void leanHome(Lean& lean, std::size_t end) {
  const std::size_t frames = std::min(HomeTicks * polish::DrawnFramesPerTick, end / HomeShare);
  const glm::vec3 left = lean[end];
  for (std::size_t frame = 0; frame < frames; ++frame) {
    const float back = static_cast<float>(frame) / static_cast<float>(frames);
    lean[end - frame] -= left * (1.0F - glm::smoothstep(0.0F, 1.0F, back));
  }
  if (frames == 0) {
    lean[end] = glm::vec3{0.0F};
  }
}

// Takes from the frames after `start` the drift that takes the lean from there to the end, so that
// every round starts and ends at zero.
void leanRound(Lean& lean, std::size_t start, glm::vec3 atStart) {
  const std::size_t frames = lean.size() - 1 - start;
  const glm::vec3 atEnd = lean.back();
  for (std::size_t frame = 1; frame <= frames; ++frame) {
    lean[start + frame] -=
        glm::mix(atStart, atEnd, static_cast<float>(frame) / static_cast<float>(frames));
  }
}

// The clip with its root where the lean takes it instead of left out.
assets::AnimationClip leaning(const assets::ModelData& model, const assets::AnimationClip& clip,
                              const Lean& lean) {
  assets::AnimationClip out = clip;
  const std::uint32_t root = *clip.rootMotionNode;
  std::erase_if(out.channels, [root](const assets::AnimationChannel& channel) {
    return channel.node == root && channel.path == assets::ChannelPath::Translation;
  });
  out.rootMotionNode.reset();
  assets::AnimationChannel channel{
      .node = root, .path = assets::ChannelPath::Translation, .times = {}, .values = {}};
  const float rate = static_cast<float>(clip.ticksPerSecond * polish::DrawnFramesPerTick);
  for (std::size_t frame = 0; frame < lean.size(); ++frame) {
    channel.times.push_back(static_cast<float>(frame) / rate);
    channel.values.emplace_back(model.nodes[root].rest.translation + lean[frame], 0.0F);
  }
  out.channels.push_back(std::move(channel));
  return out;
}

// Whether the model comes from the pack made of the player's disc, whose species are the drawn
// ones.
bool ofBasePack(const assets::VirtualFileSystem& files, const assets::AssetId& model) {
  const assets::AssetSource* source = files.resolve(model);
  return source != nullptr &&
         std::ranges::any_of(files.packs(), [source](const assets::MountedPack& pack) {
           return pack.manifest.id == source->packId && pack.origin == assets::PackOrigin::Engine &&
                  pack.manifest.layer == assets::Layer::Base;
         });
}

} // namespace

std::vector<glm::vec3> rootLean(const assets::ModelData& model, const assets::AnimationClip& clip,
                                const assets::AnimationClip& drawn) {
  Lean lean(clip.tickCount == 0 ? 1 : ((clip.tickCount - 1) * polish::DrawnFramesPerTick) + 1);
  const double rate = clip.ticksPerSecond * polish::DrawnFramesPerTick;
  for (std::size_t frame = 1; frame < lean.size(); ++frame) {
    const double at = static_cast<double>(frame) / rate;
    lean[frame] = animation::rootMotion(model, drawn, at) - animation::rootMotion(model, clip, at);
  }
  std::size_t end = lean.size() - 1;
  if (clip.repeat) {
    const auto start = static_cast<std::size_t>(std::lround(clip.repeat->start * rate));
    if (start < end) {
      leanRound(lean, start, lean[start]);
      end = start;
    }
  }
  leanHome(lean, end);
  const float limit = MaxLean * heightOf(model);
  if (!clip.repeat &&
      std::ranges::any_of(lean, [limit](const glm::vec3& at) { return glm::length(at) > limit; })) {
    std::ranges::fill(lean, glm::vec3{0.0F});
  }
  return lean;
}

void SmoothClips::add(const assets::ModelData& model, const polish::DrawnClip& drawn) {
  const assets::AnimationClip* clip = model.findClip(drawn.id);
  if (clip == nullptr) {
    return;
  }
  auto placed = polish::withDrawnTracks(model, *clip, drawn);
  if (!placed) {
    core::logWarning("field: {}", placed.error().message);
    return;
  }
  assets::AnimationClip carried =
      placed->rootMotionNode ? leaning(model, *placed, rootLean(model, *clip, *placed)) : *placed;
  clips_.insert_or_assign(drawn.id,
                          Drawn{.placed = std::move(*placed), .carried = std::move(carried)});
}

const assets::AnimationClip* SmoothClips::of(const assets::AnimationClip& clip,
                                             bool carried) const {
  const auto found = clip.id ? clips_.find(*clip.id) : clips_.end();
  if (found == clips_.end()) {
    return nullptr;
  }
  return carried ? &found->second.carried : &found->second.placed;
}

std::shared_ptr<const SmoothClips> smoothClipsOf(const FieldCore& core, const FieldActor& actor) {
  const std::string_view model = actor.character.model.str();
  if (core.drawnClips == nullptr || !model.starts_with(SpeciesModelFolder) ||
      !model.ends_with(SpeciesModelName) || !ofBasePack(*core.files, actor.character.model)) {
    return nullptr;
  }
  const auto drawn =
      polish::drawnClipsOf(*core.drawnClips, model.substr(SpeciesModelFolder.size(),
                                                          model.size() - SpeciesModelFolder.size() -
                                                              SpeciesModelName.size()));
  if (!drawn) {
    core::logWarning("field: {} is drawn with its own clips: {}", model, drawn.error().message);
    // Every species has its entry, so the archive is damaged: the next start makes it again.
    std::error_code ignored;
    std::filesystem::remove(core.drawnClips->archive(), ignored);
    return nullptr;
  }
  auto clips = std::make_shared<SmoothClips>();
  for (const polish::DrawnClip& clip : *drawn) {
    clips->add(*actor.model, clip);
  }
  return clips;
}

bool carriedByClip(const FieldCore& core, const FieldActor& actor) {
  const entt::registry& registry = core.world.registry();
  const auto* carried = registry.try_get<game::field::ClipRootMotion>(actor.entity);
  if (carried == nullptr || carried->held) {
    return false;
  }
  const auto* scripted = registry.try_get<game::field::ScriptedActor>(actor.entity);
  return scripted == nullptr || scripted->velocity == glm::vec3{0.0F} ||
         scripted->glide != game::field::ScriptGlide::ReplacesClipMotion;
}

} // namespace dwe::app
