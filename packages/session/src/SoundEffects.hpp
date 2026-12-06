#pragma once

#include <Audio.hpp>
#include <EffectBank.hpp>
#include <VirtualFileSystem.hpp>

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace dwe::session {

// The loaded effect banks and the sounds played from them. A bank that does not load leaves its
// slot silent, with one warning, and a sound that does not play warns once.
class SoundEffects {
public:
  SoundEffects(audio::Audio* audio, const assets::VirtualFileSystem* files);

  // Plays `sound` of the bank in `folder` (the folder of `slot`, empty for none).
  std::optional<std::vector<audio::VoiceId>> play(std::int64_t slot, std::int64_t sound,
                                                  const std::optional<std::string>& folder);
  // Plays a sound that stopHeld can cut, returning its handle.
  std::optional<std::int64_t> playHeld(std::int64_t slot, std::int64_t sound,
                                       const std::optional<std::string>& folder);
  void stopHeld(std::int64_t held);
  // Lets go of the banks not in `used`.
  void keepOnly(const std::set<std::string, std::less<>>& used);

private:
  const audio::EffectBank* bank(const std::string& folder);
  // Whether a sound has not warned yet; marks it as warned.
  bool firstWarning(std::int64_t slot, std::int64_t sound);

  audio::Audio* audio_;
  const assets::VirtualFileSystem* files_;
  std::map<std::string, audio::EffectBank, std::less<>> banks_;
  // Kept across maps, so a bank that failed to load is not tried (or reported) again.
  std::set<std::string, std::less<>> failedBanks_;
  std::set<std::pair<std::int64_t, std::int64_t>> warnedSounds_;
  // The voices of the held sounds, by handle.
  std::map<std::int64_t, std::vector<audio::VoiceId>> held_;
  std::int64_t nextHeld_ = 0;
};

} // namespace dwe::session
