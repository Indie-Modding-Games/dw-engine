#include "field/actors/ActorFlames.hpp"

#include <dwe/core/log.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "field/actors/FieldActor.hpp"
#include "field/actors/FieldCast.hpp"
#include "field/actors/FlameTexture.hpp"
#include "field/scene/FieldCore.hpp"

namespace dwe::app {

void ActorFlames::advanceFlames(double seconds) {
  // The original's field draws 20 frames a second (main.c: gameLoop waits VSync(3)).
  constexpr double OriginalFrameSeconds = 1.0 / 20.0;
  flameSeconds_ += seconds;
  std::optional<std::uint32_t> strip;
  while (flameSeconds_ >= OriginalFrameSeconds) {
    flameSeconds_ -= OriginalFrameSeconds;
    if (const auto shown = flameStripFrame(++flameFrame_)) {
      strip = shown;
    }
  }
  if (!strip) {
    return;
  }
  for (const std::unique_ptr<FieldActor>* actor : {&cast_.playerActor, &cast_.partnerActor}) {
    if (*actor) {
      flickerFlames(**actor, *strip);
    }
  }
  for (const std::unique_ptr<FieldActor>& npc : cast_.npcActors) {
    if (npc) {
      flickerFlames(*npc, *strip);
    }
  }
  for (const auto& [id, fighter] : cast_.stageFighters) {
    flickerFlames(*fighter, *strip);
  }
}

void ActorFlames::flickerFlames(const FieldActor& actor, std::uint32_t strip) {
  if (!widths_) {
    widths_ = core_.files != nullptr ? FlameWidths::load(*core_.files) : FlameWidths{};
  }
  const std::optional<std::uint32_t> width = widths_->of(actor.character.model.str());
  if (!width || !actor.model || actor.model->images.empty()) {
    return;
  }
  const std::vector<std::byte> pixels =
      flameStripPixels(actor.model->images.front(), *width, strip);
  if (pixels.empty()) {
    return;
  }
  if (auto updated = core_.models->updateImage(
          actor.handle, 0, {.x = 0, .y = 0, .width = *width, .height = FlameStripRows}, pixels);
      !updated) {
    core::logWarning("field: {}: flame strip: {}", actor.character.model.str(),
                     updated.error().message);
  }
}

} // namespace dwe::app
