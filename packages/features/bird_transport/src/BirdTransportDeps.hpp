#pragma once

#include <OptionalPort.hpp>
#include <dwe/assets/digimon_table.hpp>
#include <dwe/game/story/story_ports.hpp>
#include <dwe/session/story_lock.hpp>

#include <cstdint>

namespace dwe::session {
class BirdTransport;
class GameSession;
} // namespace dwe::session

namespace dwe::ui {
class Ui;
} // namespace dwe::ui

namespace dwe::features::bird_transport {

// The refusal's sound when the game has no sound.
class SilentSound final : public game::story::SoundPort {
public:
  void playSound(std::int64_t /*slot*/, std::int64_t /*sound*/) override {}
};

// What the bird transport needs; they must outlive the feature. Without the story lock every
// place is open; without the species table the carrier's name is empty.
struct BirdTransportDeps {
  using Sound = modules::OptionalPort<game::story::SoundPort, SilentSound>;
  using Lock = modules::OptionalPort<const session::StoryLock, session::StoryLock>;
  using Species = modules::OptionalPort<const assets::DigimonTable, assets::DigimonTable>;

  session::BirdTransport& transport;
  ui::Ui& ui;
  // The player's name for the yes-or-no.
  const session::GameSession& session;
  Sound sound{};
  Lock lock{};
  Species species{};
};

} // namespace dwe::features::bird_transport
