#include "dialogue/DialogueView.hpp"

namespace dwe::game::story {

Speaker speakerOf(std::int64_t owner) {
  if (owner == NoSpeaker) {
    return {};
  }
  if (owner == PlayerSpeaker) {
    return {.kind = SpeakerKind::Player};
  }
  if (owner == PartnerSpeaker) {
    return {.kind = SpeakerKind::Partner};
  }
  if (owner >= FirstSpecialSpeaker) {
    return {.kind = SpeakerKind::Special, .number = owner - FirstSpecialSpeaker};
  }
  return {.kind = SpeakerKind::Character, .number = owner};
}

} // namespace dwe::game::story
