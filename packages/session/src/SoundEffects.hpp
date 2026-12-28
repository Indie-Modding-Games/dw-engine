#pragma once

#include <Audio.hpp>
#include <EffectBank.hpp>
#include <VirtualFileSystem.hpp>

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace dwe::session {

// The loaded effect banks and the sounds played from them. A bank that does not load leaves its
// slot silent, with one warning, and a sound that does not play warns once.
class SoundEffects {
public:
  SoundEffects(audio::Audio* audio, const assets::VirtualFileSystem* files);

  // Plays `sound` of the first bank in `folders` (the banks of `slot`, empty for none) that has
  // it, at `level` times its own gain; when none has it, the first one that loads warns.
  std::optional<std::vector<audio::VoiceId>> play(std::int64_t slot, std::int64_t sound,
                                                  std::span<const std::string> folders,
                                                  float level = 1.0F);
  // Plays a sound that stopHeld can cut, returning its handle.
  std::optional<std::int64_t> playHeld(std::int64_t slot, std::int64_t sound,
                                       std::span<const std::string> folders);
  // Whether a bank in `folders` has `sound`.
  [[nodiscard]] bool has(std::span<const std::string> folders, std::int64_t sound);
  void stopHeld(std::int64_t held);
  // Lets go of the banks not in `used`.
  void keepOnly(const std::set<std::string, std::less<>>& used);

private:
  const audio::EffectBank* bank(const std::string& folder);
  // The first bank in `folders` that has `sound`, else the first one that loads, with its folder.
  std::pair<const std::string*, const audio::EffectBank*>
  bankWith(std::span<const std::string> folders, std::int64_t sound);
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
