#include "motion/MotionWaits.hpp"

#include <CoreLog.hpp>

#include <string>

#include "motion_messages.hpp"

namespace dwe::game::story::motion {

namespace messages = motion_messages;

namespace {

// wait_for_entity's ids beyond the characters (script_interp.c:1332-1393): every slot, the camera,
// the slots of the map's objects, and the partner's sync.
constexpr std::int64_t WaitAll = 0xFF;
constexpr std::int64_t WaitCamera = 0xC8;
constexpr std::int64_t WaitPartnerSync = 0xC9;
constexpr std::int64_t WaitFirstObject = 0xCA;
constexpr std::int64_t WaitLastObject = 0xD4;
constexpr std::int64_t WaitClearedPartnerSync = 0xD5;
// The training overlay's load: the engine has no overlays, so it is always loaded.
constexpr std::int64_t WaitTrainingLoaded = 0xD6;

} // namespace

std::function<bool()> MotionWaits::waitFor(std::int64_t what) {
  std::int64_t slot = 0;
  if (what == WaitAll) {
    core::logDebug("{}", messages::formatMessage(messages::WaitFor, what, "every slot"));
    return [this] { return partnerSynced() && slots_->empty(); };
  }
  if (what == WaitPartnerSync || what == WaitClearedPartnerSync) {
    if (what == WaitClearedPartnerSync) {
      partnerSync_ = false;
    }
    core::logDebug("{}", messages::formatMessage(messages::WaitFor, what, "the partner's sync"));
    return [this] { return partnerSynced(); };
  }
  if (what == WaitTrainingLoaded) {
    return [] { return true; };
  }
  if (what == WaitCamera) {
    slot = CameraSlot;
  } else if (what >= WaitFirstObject && what <= WaitLastObject) {
    slot = what - WaitFirstObject + FirstObjectSlot;
  } else if (const auto character = characters_->slotOf(what)) {
    slot = *character;
  } else {
    core::logWarning("{}", messages::formatMessage(messages::WaitNoCharacter, what));
    return [] { return true; };
  }
  core::logDebug("{}", messages::formatMessage(messages::WaitFor, what, slot));
  return [this, slot] { return !slots_->holds(slot); };
}

bool MotionWaits::partnerSynced() const {
  if (!partnerSync_ && !syncConnected_) {
    core::logWarning("{}", std::string{messages::SyncUnconnected});
    return true;
  }
  return partnerSync_;
}

} // namespace dwe::game::story::motion
