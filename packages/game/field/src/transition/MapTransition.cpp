#include <CoreLog.hpp>
#include <Field.hpp>
#include <MapTransition.hpp>

#include <utility>

namespace dwe::game::field {

MapTransition::MapTransition(Field& field, const FieldBodies& bodies)
    : field_(&field), fadeIn_(bodies), fadeOut_(bodies) {}

void MapTransition::enter() {
  fadeOut_.reset();
  faded_ = {};
  fadeIn_.stop();
}

std::optional<std::pair<MapChange, bool>> MapTransition::arrive() {
  fadeIn_.start(field_->rules().transition.fadeInFrames, fadeOut_.takeWalked());
  return std::exchange(queued_, std::nullopt);
}

void MapTransition::startPlay() {
  const TransitionRules& rules = field_->rules().transition;
  core::logDebug("[port:field] main (main.c:3494): play starts on {}: fadeFromBlack({}), the "
                 "player free",
                 field_->terrain().mapId(), rules.startFadeInFrames);
  fadeIn_.start(rules.startFadeInFrames, false);
}

std::optional<MapChange> MapTransition::takeMapChange() {
  if (!faded_.change) {
    return std::nullopt;
  }
  faded_.waiting = true;
  return std::exchange(faded_.change, std::nullopt);
}

void MapTransition::startScriptedMapChange(MapChange change, bool showName) {
  core::logDebug("[port:field] scriptTickChangeMap (map.c:5277): to {} exit {}, name {}, queued {}",
                 change.map, change.exit, showName, faded_.waiting);
  if (faded_.waiting) {
    queued_ = std::pair{std::move(change), showName};
    return;
  }
  faded_.change.reset();
  leave(std::move(change));
  fadeOut_.scripted(showName);
  fadeIn_.stop();
  field_->triggers().exploration().dropChoice();
}

float MapTransition::fadeLevel() const {
  if (fadeOut_.active()) {
    return fadeOut_.darkness();
  }
  if (faded_.any()) {
    // The frame that loads the new map already draws the fade in's first shade.
    const TransitionRules& rules = field_->rules().transition;
    return shadeDarkness(rules, fadeInShade(rules, 1));
  }
  return fadeIn_.darkness();
}

std::optional<std::string_view> MapTransition::mapComing() const {
  return fadeOut_.active() ? std::optional<std::string_view>{fadeOut_.target()} : std::nullopt;
}

std::optional<std::string_view> MapTransition::mapNameShown() const {
  if (!fadeOut_.nameShown(faded_.any())) {
    return std::nullopt;
  }
  return std::string_view{fadeOut_.target()};
}

void MapTransition::releaseShade() {
  if (!fadeIn_.takeHeld() || mapChangePending()) {
    return;
  }
  const std::int32_t frames = field_->rules().transition.fadeInFrames;
  core::logDebug("[port:field] fadeFromBlack (fade.c): no map change follows the held fade, the "
                 "screen fades back in over {} frames",
                 frames);
  fadeIn_.start(frames, false);
}

void MapTransition::leave(MapChange change) {
  const std::optional<std::int32_t> from = fadeIn_.shadeNow();
  fadeIn_.takeHeld();
  fadeOut_.start(std::move(change), from);
  field_->actors().host().dropMoveTarget();
}

bool MapTransition::walkOut(float seconds) {
  if (!fadeOut_.active()) {
    return false;
  }
  faded_.change = fadeOut_.walk(seconds);
  return true;
}

} // namespace dwe::game::field
