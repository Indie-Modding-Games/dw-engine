#pragma once

#include <ClipMotion.hpp>
#include <CoreError.hpp>
#include <FieldBodies.hpp>
#include <FieldInput.hpp>
#include <MapDocument.hpp>
#include <PartnerFollow.hpp>
#include <PlayerWalk.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace dwe::game::field {

class Field;

// A guest's partner: it follows its player as the host's partner follows the host.
struct GuestPartner {
  scene::Entity entity{};
  PartnerFollow follow{};
  float radius = 0.0F;
  scene::Motion motion = scene::Motion::Idle;
};

// A guest's body on the shared field. Map, NPCs, scripts and transitions remain owned once by
// Field; its partner is absent until the app supplies one.
struct GuestPlayer {
  PlayerId id = GuestPlayerId;
  scene::Entity entity{};
  FieldInput input;
  bool waitingAtWarp = false;
  // Still in its arrival's grace on its owner's screen (setArriving).
  bool arriving = false;
  PlayerWalk walk;
  std::optional<GuestPartner> partner;
  // Where the owner says the body is (drive): placed there instead of walking.
  std::optional<CharacterState> driven;
  std::optional<CharacterState> drivenPartner;
  // The owner's placements count the body last stood at.
  std::optional<std::uint8_t> drivenPlacements;
};

// The guests' players on a shared field (co-op), and their partners.
class GuestPlayers {
public:
  GuestPlayers(Field& field, const FieldBodies& bodies);

  // Sets a player's intent for the next ticks; the host's id sets the host's.
  [[nodiscard]] bool setInput(PlayerId id, const FieldInput& input);
  // Adds a guest body (any id but the host's, below MaxFieldPlayers) to this shared field. Its
  // optional companion remains absent until the app provides a guest profile.
  core::Result<void> add(PlayerId id, assets::SpawnPoint spawn);
  core::Result<void> addNearHost(PlayerId id);
  // Takes a guest body and its partner out of the field (the player left the session); false when
  // there was none.
  bool remove(PlayerId id);
  // Moves a guest body to where its owner says it is, every tick from now on, instead of walking it
  // from its input: the owner simulates its own player and the session's authority checked the
  // state. The body is placed as it is, without collision, warps or input; its partner follows it
  // as usual. Nothing undoes it until the player is placed again (placeGuestsNearHost) or driven
  // with nothing. False when there is no such guest.
  bool drive(PlayerId id, std::optional<CharacterState> state);
  // Whether no enemy notices this guest yet: its owner's game is still letting it into the map.
  void setArriving(PlayerId id, bool arriving);
  // The same for a guest's partner held by its owner's game (a gym course, a scene); nothing lets
  // it follow again from where it stands. False when that guest has no partner.
  bool drivePartner(PlayerId id, std::optional<CharacterState> state);
  // Gives a guest player its partner: it follows that player as the host's partner follows the
  // host (PartnerFollow, on the same frames), with no script, care or battle of its own. `clips`
  // are its model's by original id (empty: it walks and runs at the partner rules' speeds). Adding
  // it again replaces the model and the clips.
  core::Result<void> addPartner(PlayerId id, std::string model, float radius,
                                assets::ClipMotions clips = {});
  // The host's id answers for the host.
  [[nodiscard]] std::optional<CharacterState> player(PlayerId id) const;
  [[nodiscard]] std::optional<scene::Entity> playerEntity(PlayerId id) const;
  [[nodiscard]] std::optional<CharacterState> partner(PlayerId id) const;
  [[nodiscard]] std::optional<scene::Entity> partnerEntity(PlayerId id) const;
  [[nodiscard]] bool waitingAtWarp(PlayerId id) const;
  // The host and the guests.
  [[nodiscard]] std::size_t count() const { return players_.size() + 1; }
  [[nodiscard]] auto& players(this auto& self) { return self.players_; }
  [[nodiscard]] auto* find(this auto& self, PlayerId id) {
    const auto found = std::ranges::find(self.players_, id, &GuestPlayer::id);
    return found != self.players_.end() ? &*found : nullptr;
  }

private:
  Field* field_;
  const FieldBodies* bodies_;
  std::vector<GuestPlayer> players_;
};

} // namespace dwe::game::field
