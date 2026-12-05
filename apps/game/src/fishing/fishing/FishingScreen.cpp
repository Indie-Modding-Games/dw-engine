#include "FishingScreen.hpp"

#include <CoreLog.hpp>
#include <InventoryAdapter.hpp>
#include <NameKeys.hpp>
#include <StoryAdapter.hpp>

#include <algorithm>
#include <string>
#include <utility>

#include "FishingCameraView.hpp"
#include "FishingWaterPrims.hpp"
#include "core/ui/Messages.hpp"
#include "field/FieldFeature.hpp"
#include "field/scene/FieldParts.hpp"
#include "fishing_look.hpp"

namespace dwe::app {
namespace {

using game::fishing::FishingEvent;
using game::fishing::FishingEventKind;
using game::fishing::FishingMessage;

constexpr std::string_view AvailabilitySetting = "pause_menu.fishing";
constexpr std::string_view TensionSetting = "fishing_hud.tension";

constexpr std::string_view CaughtText = "fishing.caught";
constexpr std::string_view CaughtLetGoText = "fishing.caught_let_go";
constexpr std::string_view StuckText = "fishing.stuck";
constexpr std::string_view StuckBagFullText = "fishing.stuck_bag_full";

// The original's frame: the fishing counts its timers in 20ths of a second.
constexpr double FishingFrameSeconds = 1.0 / 20.0;

// FISH_getRodTipPos: the bone of the hand and the rod's grip on it, and where the bobber and the
// bait hang below it, in original units (y down).
constexpr std::uint32_t HandNode = 6;
constexpr glm::vec3 GripOffset{28.0F, 0.0F, 2.0F};
constexpr float BobberDrop = 17.0F;
constexpr float BaitDrop = 93.0F;
// Without the hand that holds the rod (fishingRodPose), its tip is taken this far ahead of the
// hand and this high above it.
constexpr float RodReach = 160.0F;
constexpr float RodRise = 120.0F;
// A hand where the model has no such bone.
constexpr float HandHeight = 100.0F;

std::string_view textOf(FishingMessage message) {
  switch (message) {
  case FishingMessage::BaitTaken:
    return "fishing.bait_taken";
  case FishingMessage::TooLate:
    return "fishing.too_late";
  case FishingMessage::TooSoon:
    return "fishing.too_soon";
  case FishingMessage::Hooked:
    return "fishing.hooked";
  case FishingMessage::LineCut:
    return "fishing.line_cut";
  case FishingMessage::HookLost:
    return "fishing.hook_lost";
  case FishingMessage::Snagged:
    return "fishing.snagged";
  }
  return "fishing.too_late";
}

// tamerTickFishing: triggerSeadramonCutscene (script_common.c:3057) calls the map-head section.
void askSeaSerpentScene(session::StoryAdapter* story, std::int32_t section) {
  if (story == nullptr) {
    core::logInfo("{}", messages::SeaSerpentScene);
    return;
  }
  const auto outcome = story->request({.script = game::story::StoryRunner::MapHeadScript,
                                       .section = static_cast<std::uint16_t>(section)},
                                      game::story::StartTiming::NextFrame);
  core::logDebug("[port:fishing] triggerSeadramonCutscene (script_common.c:3057): section {} of "
                 "the map-head script {}",
                 section,
                 outcome == game::story::RequestOutcome::Accepted ? "asked for" : "dropped");
}

} // namespace

FishingScreen::FishingScreen(session::FishingAdapter& fishing,
                             const session::InventoryAdapter& inventory,
                             session::GameSession& session, ui::Ui& ui,
                             game::story::SoundPort* sound, session::StoryAdapter* story)
    : deps_{.fishing = &fishing,
            .inventory = &inventory,
            .session = &session,
            .ui = &ui,
            .sound = sound,
            .story = story},
      controller_(fishing, inventory, ui) {}

void FishingScreen::enterMap(FieldFeature& scene, std::string_view mapId) {
  deps_.fishing->enterMap(mapId);
  scene.parts().actors.playerSceneClip.setPlayerClip(std::nullopt);
  scene.parts().overlays.storyOverlay.setExtraMarkers({});
  scene.parts().overlays.storyOverlay.setMinigamePrims({});
  waterShown_ = false;
  scene.parts().view.camera.setCameraPixel(std::nullopt);
  // Leaving the map ends the fishing (FISH_deinitialize, FISH_endFishing): FISH_closeBaitMenuIfOpen
  // and FISH_shutdownTextBox.
  deps_.ui->hide(FishingBaitDocument);
  controller_.notices().clear();
  if (gaugeShown_) {
    deps_.ui->hide(FishingHudDocument);
    gaugeShown_ = false;
  }
  frameSeconds_ = 0.0;
}

void FishingScreen::update(bool fieldIdle) {
  const session::FishingAvailability availability =
      fieldIdle ? deps_.fishing->availability() : session::FishingAvailability::None;
  const auto offer = static_cast<std::int32_t>(availability);
  if (offered_ != offer) {
    offered_ = offer;
    deps_.ui->setSetting(AvailabilitySetting, static_cast<double>(offer));
  }
}

void FishingScreen::tick(FieldFeature& scene, const FishingButtons& buttons, double seconds) {
  presses_.latch(buttons);
  game::fishing::Fishing* water = deps_.fishing->fishing();
  if (water == nullptr) {
    return;
  }
  frameSeconds_ += seconds;
  while (frameSeconds_ >= FishingFrameSeconds && water->fishing()) {
    frameSeconds_ -= FishingFrameSeconds;
    if (!controller_.noticeShown()) {
      frame(scene);
    } else if (const render::MapCamera* camera = scene.parts().view.camera.camera()) {
      // FISH_scrollViewToTarget: the fishing waits on the notice while the view turns to it.
      water->scrollToNotice(controller_.notices().target(), FishingCameraView{*camera});
    }
  }
  if (!water->fishing()) {
    frameSeconds_ = 0.0;
  }
  showFishingCamera(scene, *water);
  // The fish, the rod and the bobber are drawn as the original's (showFishingWater).
  scene.parts().overlays.storyOverlay.setExtraMarkers({});
  showFishingWater(scene, *deps_.fishing, deps_.inventory->items());
  waterShown_ = true;
  showGauge();
}

void FishingScreen::tickWater(FieldFeature& scene, double seconds) {
  if (deps_.fishing->fishing() == nullptr) {
    // The water went with the map still loaded (partnerTickDying: deinitializeFishing): its fish,
    // serpent and ripples leave the lake.
    if (waterShown_) {
      scene.parts().overlays.storyOverlay.setMinigamePrims({});
      waterShown_ = false;
    }
    return;
  }
  if (active()) {
    return;
  }
  frameSeconds_ += seconds;
  while (frameSeconds_ >= FishingFrameSeconds) {
    frameSeconds_ -= FishingFrameSeconds;
    frame(scene);
  }
  showFishingWater(scene, *deps_.fishing, deps_.inventory->items());
  waterShown_ = true;
}

void FishingScreen::hideWater(FieldFeature& scene) {
  if (deps_.fishing->fishing() != nullptr) {
    scene.parts().overlays.storyOverlay.setMinigamePrims({});
    waterShown_ = false;
  }
}

game::fishing::FishingInput FishingScreen::inputOf(const FieldFeature& scene) const {
  const game::field::CharacterState& player = scene.field().actors().host().state();
  const glm::vec3 facing = assets::forwardOfYaw(player.yaw);
  const glm::vec3 hand = scene.parts()
                             .actors.actorPoses.playerNodePoint(HandNode, GripOffset)
                             .value_or(player.position + glm::vec3{0.0F, HandHeight, 0.0F});
  const game::fishing::Fishing& water = *deps_.fishing->fishing();
  // FISH_updateRodPose: the line starts at the rod's tip.
  const std::optional<game::fishing::RodPose> rod = fishingRodPose(scene, water);
  const glm::vec3 tip = rod ? rod->tip : hand + facing * RodReach + glm::vec3{0.0F, RodRise, 0.0F};
  return {.confirmPressed = presses_.confirmPressed,
          .confirmHeld = presses_.confirmDown,
          .confirmReleased = presses_.confirmReleased,
          .cancelPressed = presses_.cancelPressed,
          .cameraPressed = presses_.cameraPressed,
          .cameraHeld = presses_.cameraDown,
          .turnLeft = presses_.buttons.left,
          .turnRight = presses_.buttons.right,
          .lookUp = presses_.buttons.up,
          .lookDown = presses_.buttons.down,
          .animationPlaying = scene.parts().actors.playerSceneClip.playerClipPlaying(),
          .lineStart = tip,
          .bobberRest = hand - glm::vec3{0.0F, BobberDrop, 0.0F},
          .baitHold = hand - glm::vec3{0.0F, BaitDrop, 0.0F},
          .player = player.position,
          .playerFacing = facing,
          .hour = deps_.session->clock().time().hour,
          .hasBait = water.choosingBait() || !deps_.fishing->baits().empty()};
}

void FishingScreen::frame(FieldFeature& scene) {
  const render::MapCamera* camera = scene.parts().view.camera.camera();
  if (camera == nullptr) {
    return;
  }
  const FishingCameraView view{*camera};
  const game::fishing::FishingInput input = inputOf(scene);
  presses_.clear();
  const game::fishing::FishingOutput out =
      deps_.fishing->fishing()->tick(input, view, deps_.session->random());
  follow(scene, out);
}

void FishingScreen::follow(FieldFeature& scene, const game::fishing::FishingOutput& out) {
  float yaw = scene.field().actors().host().state().yaw;
  if (out.playerTurn != 0) {
    yaw += assets::yawFromOriginal(out.playerTurn);
  }
  if (out.playerRotation) {
    yaw = assets::yawFromOriginal(*out.playerRotation);
  }
  if (yaw != scene.field().actors().host().state().yaw) {
    scene.parts().actors.actorPoses.setPlayerYaw(yaw);
  }
  glm::vec3 catchTarget = deps_.fishing->fishing()->bobber();
  for (const FishingEvent& event : out.events) {
    switch (event.kind) {
    case FishingEventKind::Sound:
      if (deps_.sound != nullptr) {
        deps_.sound->playSound(deps_.fishing->soundSlot(), event.value);
      }
      break;
    case FishingEventKind::Animation:
      scene.parts().actors.playerSceneClip.setPlayerClip(static_cast<std::uint32_t>(event.value));
      break;
    case FishingEventKind::Message:
      controller_.notices().push(
          {.text = std::string{textOf(static_cast<FishingMessage>(event.value))},
           .item = {},
           .size = 0,
           .target = event.position});
      break;
    case FishingEventKind::FishCaught:
    case FishingEventKind::JunkCaught:
      catchTarget = event.position;
      break;
    case FishingEventKind::OpenBaitMenu:
      controller_.openBaitMenu();
      break;
    case FishingEventKind::Ended:
      scene.parts().actors.playerSceneClip.setPlayerClip(std::nullopt);
      break;
    case FishingEventKind::SeaSerpentLanded:
      // The fishing stays off on the map (setFishingDisabled).
      askSeaSerpentScene(deps_.story, event.value);
      break;
    default:
      break;
    }
  }
  noteCatches(out, catchTarget);
  controller_.notices().showNext();
}

void FishingScreen::noteCatches(const game::fishing::FishingOutput& out, glm::vec3 target) {
  const screens::NameKeys names{nullptr, &deps_.inventory->items(), nullptr};
  for (const session::FishingCatch& caught : deps_.fishing->apply(*deps_.session, out)) {
    const bool fish = caught.kind == session::FishingCatch::Kind::Fish;
    std::string_view text = fish ? CaughtLetGoText : StuckBagFullText;
    if (caught.kept) {
      text = fish ? CaughtText : StuckText;
    }
    controller_.notices().push({.text = std::string{text},
                                .item = names.item(caught.item),
                                .size = fish ? caught.size : 0,
                                .target = target});
  }
}

void FishingScreen::showGauge() {
  const game::fishing::Tension& tension = deps_.fishing->fishing()->tension();
  const bool shown = tension.shown && tension.limit > 0;
  if (shown) {
    // FISH_updateRodPose: from -limit (slack) to +limit (about to snap).
    const double level =
        static_cast<double>(tension.level + tension.limit) / static_cast<double>(2 * tension.limit);
    deps_.ui->setSetting(TensionSetting, std::clamp(level, 0.0, 1.0));
  }
  if (shown != gaugeShown_) {
    gaugeShown_ = shown;
    if (shown) {
      deps_.ui->show(FishingHudDocument, false);
    } else {
      deps_.ui->hide(FishingHudDocument);
    }
  }
}

} // namespace dwe::app
