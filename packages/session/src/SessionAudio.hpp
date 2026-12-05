#pragma once

#include <SessionMusic.hpp>
#include <SessionSound.hpp>
#include <StoryPorts.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace dwe::session {

class GameSession;
struct SessionParts;
struct SoundCue;

// The session's sound banks and music, which the story's orders and the battles play; a silent
// session (dwe-sim, tests) has neither and every call does nothing.
class SessionAudio {
public:
  explicit SessionAudio(SessionParts& parts);

  // The story's sound slots, or nullptr for a silent session.
  [[nodiscard]] game::story::SoundPort* sound();
  [[nodiscard]] SessionMusic* music();

  void enterMap(std::string_view map);
  void updateBgm();
  void useSceneSounds(std::optional<std::int32_t> soundId);
  void keepPartnerSounds(std::int64_t slot, std::optional<std::string> species);
  // The partner's voice and body slots (vlall and vball).
  void keepPartnerSounds(std::optional<std::string> species);
  void startBattleSounds();
  void endBattleSounds(bool won);
  void useSpeciesSounds(std::int64_t slot, std::int32_t type);
  void useEnemySounds(std::span<const std::string> species);
  void useAllySounds(std::span<const std::string> species);

private:
  std::unique_ptr<SessionSound> sound_;
  std::unique_ptr<SessionMusic> music_;
};

// Plays the cue on the session's sound slots; nothing without a session or for a silent one.
void playCue(GameSession* session, const SoundCue& cue);

} // namespace dwe::session
