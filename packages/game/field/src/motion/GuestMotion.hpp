#pragma once

#include <FieldInput.hpp>
#include <GuestPlayers.hpp>

#include <glm/vec3.hpp>

#include <cstdint>
#include <optional>

namespace dwe::game::field {

class Field;

// Next to its player, on the first free side, as a map entry puts the host's partner; on the
// player when no side fits.
void placeGuestPartner(Field& field, const GuestPlayer& player, GuestPartner& partner);
void moveGuestPartners(Field& field, std::int32_t frames);
void tickGuests(Field& field, float seconds);
void resetGuestMotion(Field& field, bool clearInput);
void placeGuestsNearHost(Field& field);
// The owners' states of the driven guests and partners (GuestPlayers::drive).
void placeDrivenGuests(Field& field);
[[nodiscard]] bool spotTaken(const Field& field, glm::vec3 spot, PlayerId self);
[[nodiscard]] std::optional<glm::vec3> freeSpotNearHost(const Field& field, PlayerId self);

} // namespace dwe::game::field
