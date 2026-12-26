#include <PartnerAreaResponse.hpp>
#include <SessionAudio.hpp>
#include <SessionAutosave.hpp>
#include <SessionField.hpp>
#include <SessionPackRecord.hpp>
#include <SessionParts.hpp>

#include <utility>

namespace dwe::session {

namespace {

game::partner::AreaResponse areaOfFieldMap(const SessionState& state) {
  if (state.field == nullptr) {
    return game::partner::AreaResponse::Neutral;
  }
  return game::partner::areaResponseOf(state.field->terrain().regions(),
                                       state.partner.species().favoredRegion);
}

} // namespace

std::optional<FieldPlace> SessionState::currentPlace() const {
  if (field != nullptr && !field->terrain().mapId().empty()) {
    const game::field::CharacterState player = field->actors().host().state();
    const game::field::CharacterState follower = field->actors().partner().state();
    const std::span<const std::size_t> gone = field->npcs().absences().goneUntilReload();
    return FieldPlace{.map = field->terrain().mapId(),
                      .spawn = {.position = player.position, .yaw = player.yaw},
                      .partner =
                          assets::SpawnPoint{.position = follower.position, .yaw = follower.yaw},
                      .goneNpcs = {gone.begin(), gone.end()}};
  }
  return savedPlace;
}

std::optional<FieldPlace> SessionState::continuePlace() const {
  std::optional<FieldPlace> place = currentPlace();
  if (place && clearedMap) {
    place->map = *clearedMap;
    place->goneNpcs.clear();
  }
  return place;
}

SessionField::SessionField(SessionParts& parts) : parts_(&parts) {}

void SessionField::attachField(const game::field::Field& field) {
  SessionState& state = *parts_->state;
  state.field = &field;
  lastMap_ = field.terrain().mapId();
  // followMap only sees later maps: slot 8 takes the bank of the map the field starts on here.
  parts_->audio->enterMap(lastMap_);
  area_ = areaOfFieldMap(state);
  if (state.playing) {
    parts_->hooks.mapEntered(lastMap_, std::nullopt);
  }
}

void SessionField::detachField() {
  SessionState& state = *parts_->state;
  state.savedPlace = state.currentPlace();
  state.field = nullptr;
  lastMap_.clear();
  area_ = game::partner::AreaResponse::Neutral;
}

void SessionField::followMap() {
  SessionState& state = *parts_->state;
  if (state.field == nullptr || state.field->terrain().mapId() == lastMap_) {
    return;
  }
  const bool changed = !lastMap_.empty();
  const std::string previous = std::exchange(lastMap_, std::string{state.field->terrain().mapId()});
  parts_->audio->enterMap(lastMap_);
  // The original works the area out on every map load (map.c: loadMap), also when a script loads
  // the map the player is on again; only a new map id gets here, so a species that changed on the
  // map keeps the old response until the next different map.
  area_ = areaOfFieldMap(state);
  if (!changed || !state.playing) {
    return;
  }
  // partner.c: setupPartnerOnWarp starts the area effects again on every map.
  state.partner.mood().enterMap();
  parts_->hooks.mapLeft(previous, lastMap_);
  parts_->hooks.mapEntered(lastMap_, previous);
  parts_->autosave->requestAutosave(game::save::AutosaveReason::MapChange);
}

const std::optional<FieldPlace>& SessionField::savedPlace() const {
  return parts_->state->savedPlace;
}

void SessionField::dropUnmountedPlace() {
  movedToFieldStart_ = parts_->desc.files != nullptr &&
                       dropPlaceOffMountedMaps(parts_->state->savedPlace, *parts_->desc.files);
}

std::optional<FieldPlace> SessionField::currentPlace() const {
  return parts_->state->currentPlace();
}

bool SessionField::playerFree() const {
  const game::field::Field* field = parts_->state->field;
  return field == nullptr ||
         (field->actors().timing().gameTimeRan() && !field->transition().mapChangePending() &&
          !field->stage().holds().heldByScript() && !field->stage().holds().heldForCare() &&
          field->stage().holds().heldForItem() == game::field::ItemHold::None &&
          !field->stage().ride().riding());
}

bool SessionField::figuresSliding() const {
  const game::field::Field* field = parts_->state->field;
  return field != nullptr && field->stage().figures().sliding();
}

bool SessionField::ridingFigure() const {
  const game::field::Field* field = parts_->state->field;
  return field != nullptr && field->stage().ride().riding();
}

game::partner::CareContext SessionField::careContext() const {
  // partner_impl.c: tickDeathCondition and tickConditions wait for tamerGetState() == 0 and
  // IS_SCRIPT_PAUSED == 1, and run only in the partner's normal state, not in a care scene
  // (partner.c: partnerTickNormal); a chest's notice stands the partner idle (tamer.c:
  // tamerTickTakeChest, partnerSetState(0xb)). A field plays the partner's pile scene (partner.c:
  // tickWildPoop).
  const game::field::Field* field = parts_->state->field;
  return {.tamerIdle = playerFree(),
          .scriptIdle = !scriptRunning_,
          .area = area_,
          .partnerNormal = field == nullptr ||
                           (!field->stage().holds().heldForCare() &&
                            field->stage().holds().heldForItem() != game::field::ItemHold::Chest),
          .fieldScenes = field != nullptr};
}

} // namespace dwe::session
