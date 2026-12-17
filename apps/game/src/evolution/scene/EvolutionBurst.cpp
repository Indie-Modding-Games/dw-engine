#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <DigimonTable.hpp>
#include <FieldParts.hpp>
#include <GameSession.hpp>
#include <MapCamera.hpp>

#include <string_view>
#include <vector>

#include "core/ui/Messages.hpp"
#include "evolution/scene/EvolutionSteps.hpp"

namespace dwe::app {
namespace {

// The original's fixed point: 4096 is 1.
constexpr std::int32_t FixedOne = 4096;
constexpr float FixedOneF = 4096.0F;
// State 0 (evl.c:384): the map's and the other characters' palettes go to black, 0 to 255 over
// the dimming's frames.
constexpr std::int32_t BurstPaletteLevelMax = 0xFF;
// The scene's images: the glow of the flashes and the rays' streak (DEFEFF's palette 1).
constexpr std::string_view BurstGlowImage = "texture/etcdat/spot256";
constexpr std::string_view SparkImage = "texture/etcdat/defeff?palette=1";
constexpr std::uint32_t BurstBitsPerMask = 64;
// The partner's voices (sound/vlall).
constexpr std::int64_t BurstPartnerVoiceSlot = 3;

EvolutionSize sizeOf(const EvolutionParts& parts, std::string_view species) {
  const assets::DigimonRow* row =
      parts.desc.species != nullptr ? parts.desc.species->find(species) : nullptr;
  if (row == nullptr) {
    return {};
  }
  return {.radius = static_cast<float>(row->radius), .height = static_cast<float>(row->height)};
}

// The partner's size on the scene's frame: the old form's, then growing to the new one's.
EvolutionSize grownSize(const EvolutionParts& parts) {
  const EvolutionRun& run = parts.run;
  const EvolutionSize from = sizeOf(parts, run.drawn);
  const EvolutionSize to = sizeOf(parts, run.target);
  if (run.frame < run.rules.grow.from) {
    return from;
  }
  if (run.frame >= run.rules.grow.to) {
    return to;
  }
  const auto at = [&](float start, float end) {
    return static_cast<float>(originalLerp(static_cast<std::int32_t>(start),
                                           static_cast<std::int32_t>(end), run.rules.grow.from,
                                           run.rules.grow.to, run.frame));
  };
  return {.radius = at(from.radius, to.radius), .height = at(from.height, to.height)};
}

void showCamera(EvolutionParts& parts) {
  parts.camera.show(parts.stage, *parts.desc.scene);
  parts.desc.scene->setStage(parts.stage);
}

void startBurst(EvolutionParts& parts) {
  EvolutionRun& run = parts.run;
  FieldFeature& scene = *parts.desc.scene;
  for (const std::int32_t sound : run.rules.burstSounds) {
    playEvolutionSound(parts, sound);
  }
  scene.parts().actors.partnerSceneClip.playPartnerClip(run.rules.clips.burst);
  run.burstClipPlaying = true;
  // evl.c:419: the first bone breaks on the frame state 2 starts.
  parts.effects.burst(run.frame, scene.parts().overlays.sceneImages.partnerBody());
  playEffectSounds(parts);
  run.setPhase(EvolutionPhase::Bursting);
}

void growPartner(EvolutionParts& parts) {
  const EvolutionRun& run = parts.run;
  const EvolutionSize from = sizeOf(parts, run.drawn);
  const EvolutionSize to = sizeOf(parts, run.target);
  const auto ratio = [](float next, float now) {
    return now > 0.0F ? static_cast<std::int32_t>((next * FixedOneF) / now) : FixedOne;
  };
  const auto scaleAt = [&](std::int32_t target) {
    return static_cast<float>(
               originalLerp(FixedOne, target, run.rules.grow.from, run.rules.grow.to, run.frame)) /
           FixedOneF;
  };
  const float across = scaleAt(ratio(to.radius, from.radius));
  parts.stage.partnerScale = {across, scaleAt(ratio(to.height, from.height)), across};
  parts.desc.scene->setStage(parts.stage);
}

} // namespace

void playEvolutionSound(EvolutionParts& parts, std::int32_t sound) {
  parts.sounds.play(parts.desc.session->audio().sound(), sound);
}

void stopEvolutionSounds(EvolutionParts& parts) {
  parts.sounds.stopAll(parts.desc.session->audio().sound());
}

void stepDimming(EvolutionParts& parts) {
  EvolutionRun& run = parts.run;
  FieldFeature& scene = *parts.desc.scene;
  const std::int32_t dimFrames = run.rules.dimFrames;
  parts.stage.sceneryDarkness =
      run.frame < dimFrames
          ? static_cast<float>(originalLerp(0, BurstPaletteLevelMax, 0, dimFrames, run.frame)) /
                static_cast<float>(BurstPaletteLevelMax)
          : 1.0F;
  scene.setStage(parts.stage);
  if (run.frame < dimFrames) {
    return;
  }
  parts.stage.sceneryDarkness = 0.0F;
  parts.camera.captureMap(scene);
  // evl.c:400: EVL_setOtherEntitiesVisible(0) and setMapLayerEnabled(0): the player and every
  // NPC off the map, only the partner on black (FieldStage::showsPlayer). The stage only masks
  // the drawing, so whoever was hidden before stays hidden after, as the saved isOnMap table
  // of the original keeps it.
  parts.stage.sceneryHidden = true;
  scene.setStage(parts.stage);
  run.setPhase(EvolutionPhase::Closing);
}

void stepClosing(EvolutionParts& parts) {
  parts.camera.close(parts.run, sizeOf(parts, parts.run.drawn), *parts.desc.scene);
  showCamera(parts);
  if (parts.run.frame == parts.run.rules.burstFrame) {
    startBurst(parts);
  }
}

void stepBursting(EvolutionParts& parts) {
  // Its particles, shards and flashes are not drawn yet.
  EvolutionRun& run = parts.run;
  const game::evolution::EvolutionSceneRules& rules = run.rules;
  if (run.frame > rules.orbitEase.from) {
    const std::int32_t step = run.frame > rules.orbitEase.to
                                  ? rules.camera.angleStep
                                  : originalLerp(0, rules.camera.angleStep, rules.orbitEase.from,
                                                 rules.orbitEase.to, run.frame);
    parts.camera.turn(step, run, grownSize(parts), *parts.desc.scene);
    showCamera(parts);
  }
  if (run.frame >= rules.grow.from && run.frame < rules.grow.to) {
    growPartner(parts);
  }
  if (run.frame == rules.roarFrame) {
    // evl.c:503: stopSound, then the roar: the burst's sounds loop until they are stopped here.
    stopEvolutionSounds(parts);
    playEvolutionSound(parts, rules.roarSound);
  }
  if (run.frame == rules.swapFrame) {
    drawNewForm(parts);
  }
  if (run.frame >= rules.endFrame) {
    // State 3: the map's camera comes back.
    parts.stage.camera.reset();
    parts.desc.scene->setStage(parts.stage);
    run.setPhase(EvolutionPhase::Restoring);
  }
}

void drawNewForm(EvolutionParts& parts) {
  EvolutionRun& run = parts.run;
  FieldFeature& scene = *parts.desc.scene;
  core::logDebug("[port:evolution] EVL_applyEvolution (evl.c:1332): draw {} at frame {}",
                 run.target, run.frame);
  if (auto shown = scene.parts().actors.speciesModels.showPartnerSpecies(run.target); !shown) {
    core::logWarning("{}", core::formatMessage(messages::PartnerModelNotShown, run.target,
                                               shown.error().message));
  }
  run.drawn = run.target;
  // evl.c:539: the new form's voices reach slot 3 with the new model.
  parts.desc.session->audio().keepPartnerSounds(BurstPartnerVoiceSlot, std::nullopt);
  parts.stage.partnerScale = glm::vec3{1.0F};
  scene.setStage(parts.stage);
  run.burstClipPlaying = false;
  scene.parts().actors.partnerSceneClip.playPartnerClip(run.rules.clips.idle);
}

void restoreScenery(EvolutionParts& parts) {
  // EVL_setOtherEntitiesVisible(1) and setMapLayerEnabled(1), the scenery and the player come
  // back, the map's sound bank, and the partner plays its last clip.
  parts.stage = {};
  parts.desc.scene->setStage(parts.stage);
  parts.effects.clear();
  parts.desc.session->audio().useSceneSounds(std::nullopt);
  parts.desc.scene->parts().actors.partnerSceneClip.playPartnerClip(parts.run.rules.clips.finish);
  parts.run.waitFrames = 0;
  parts.run.setPhase(EvolutionPhase::Finishing);
}

void playEffectSounds(EvolutionParts& parts) {
  for (const std::int32_t sound : parts.effects.takeSounds()) {
    playEvolutionSound(parts, sound);
  }
}

void showEvolutionEffects(EvolutionParts& parts) {
  FieldFeature& scene = *parts.desc.scene;
  FieldStage& stage = parts.stage;
  parts.effects.tickObjects();
  const EvolutionBody& body = scene.parts().overlays.sceneImages.partnerBody();
  EvolutionView view{
      .frame = {},
      .focalLength = parts.camera.focalLength(),
      .images = {.white = scene.parts().overlays.sceneImages.whiteTexture(),
                 .glow = scene.parts().overlays.sceneImages.sceneImage(BurstGlowImage),
                 .spark = scene.parts().overlays.sceneImages.sceneImage(SparkImage)}};
  if (stage.camera) {
    view.frame = {.view = stage.camera->view,
                  .projection = stage.camera->projection,
                  .pixelScale = scene.parts().view.camera.mapCamera().scale()};
  }
  stage.prims = stage.camera ? parts.effects.draw(body, view) : std::vector<ScenePrim>{};
  stage.partnerLift = parts.effects.lift();
  stage.partnerHiddenBones = 0;
  for (std::uint32_t bone = 0; bone < body.boneCount() && bone < BurstBitsPerMask; ++bone) {
    if (parts.effects.boneWired(bone)) {
      stage.partnerHiddenBones |= std::uint64_t{1} << bone;
    }
  }
  scene.setStage(stage);
}

} // namespace dwe::app
