#include "motion/PoseOrders.hpp"

#include <CoreLog.hpp>
#include <MapDocument.hpp>

#include "motion_messages.hpp"

namespace dwe::game::story::motion {

namespace messages = motion_messages;

void PoseOrders::lookAt(std::int64_t character, std::int64_t target) {
  if (const auto slot = slots_->slotFor("entity_look_at_entity", character)) {
    slots_->fill(*slot, character, LookAt{.target = target, .point = std::nullopt});
  }
}

void PoseOrders::setRotation(std::int64_t character, std::int64_t rotation) {
  if (const auto slot = slots_->slotFor("entity_set_rotation", character)) {
    slots_->fill(*slot, character,
                 SetRotation{.yaw = assets::yawFromOriginal(static_cast<std::int32_t>(rotation))});
  }
}

void PoseOrders::resetOrigin(std::int64_t character) {
  core::logDebug("{}", messages::formatMessage(messages::ResetOrigin, character));
  characters_->resetOrigin(character);
}

void PoseOrders::playAnimation(std::int64_t character, std::int64_t animation) {
  core::logDebug("{}", messages::formatMessage(messages::Animate, character, animation));
  if (characters_->slotOf(character)) {
    characters_->animate(character, animation);
  }
}

void PoseOrders::faceTalk(std::int64_t talker) {
  const std::optional<std::int64_t> slot = characters_->slotOf(talker);
  if (!slot) {
    return;
  }
  core::logDebug("{}", messages::formatMessage(messages::TalkFacing, talker));
  slots_->fill(*slot, talker, LookAt{.target = PlayerScriptId, .point = std::nullopt});
  slots_->fill(0, PlayerScriptId, LookAt{.target = talker, .point = std::nullopt});
}

} // namespace dwe::game::story::motion
