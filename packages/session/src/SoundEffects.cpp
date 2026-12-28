#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <SessionMessages.hpp>
#include <SoundEffects.hpp>

#include <algorithm>
#include <utility>

namespace dwe::session {

SoundEffects::SoundEffects(audio::Audio* audio, const assets::VirtualFileSystem* files)
    : audio_(audio), files_(files) {}

std::optional<std::vector<audio::VoiceId>> SoundEffects::play(std::int64_t slot, std::int64_t sound,
                                                              std::span<const std::string> folders,
                                                              float level) {
  if (folders.empty()) {
    core::logDebug("[port:audio] playSound (sound.c:641): slot={} sound={} bank=none", slot, sound);
    if (!firstWarning(slot, sound)) {
      return std::nullopt;
    }
    core::logWarning("{}", core::formatMessage(messages::SoundNoSlot, slot, sound));
    return std::nullopt;
  }
  const auto [folder, effects] = bankWith(folders, sound);
  core::logDebug("[port:audio] playSound (sound.c:641): slot={} sound={} bank={}", slot, sound,
                 folder != nullptr ? *folder : folders.front());
  if (effects == nullptr) {
    return std::nullopt;
  }
  if (!std::in_range<std::uint32_t>(sound)) {
    if (!firstWarning(slot, sound)) {
      return std::nullopt;
    }
    core::logWarning("{}", core::formatMessage(messages::SoundNotPlayed, *folder, sound,
                                               messages::SoundOutOfRange));
    return std::nullopt;
  }
  auto played = effects->play(*audio_, static_cast<std::uint32_t>(sound), level);
  if (!played) {
    if (firstWarning(slot, sound)) {
      core::logWarning("{}", core::formatMessage(messages::SoundNotPlayed, *folder, sound,
                                                 played.error().message));
    }
    return std::nullopt;
  }
  return std::move(*played);
}

bool SoundEffects::has(std::span<const std::string> folders, std::int64_t sound) {
  return std::in_range<std::uint32_t>(sound) &&
         std::ranges::any_of(folders, [&](const std::string& folder) {
           const audio::EffectBank* effects = bank(folder);
           return effects != nullptr && effects->has(static_cast<std::uint32_t>(sound));
         });
}

std::optional<std::int64_t> SoundEffects::playHeld(std::int64_t slot, std::int64_t sound,
                                                   std::span<const std::string> folders) {
  // Held sounds that ended on their own are let go first, so the map does not grow.
  std::erase_if(held_, [this](const auto& entry) {
    return std::ranges::none_of(entry.second,
                                [this](audio::VoiceId voice) { return audio_->isActive(voice); });
  });
  std::optional<std::vector<audio::VoiceId>> voices = play(slot, sound, folders);
  if (!voices) {
    return std::nullopt;
  }
  const std::int64_t handle = nextHeld_++;
  core::logDebug("[port:audio] playSound2 (sound.c): slot={} sound={} held={} voices={}", slot,
                 sound, handle, voices->size());
  held_.emplace(handle, std::move(*voices));
  return handle;
}

void SoundEffects::stopHeld(std::int64_t held) {
  const auto found = held_.find(held);
  if (found == held_.end()) {
    return;
  }
  core::logDebug("[port:audio] thunkStopSoundMask (sound.c): held={}", held);
  for (const audio::VoiceId voice : found->second) {
    audio_->stop(voice);
  }
  held_.erase(found);
}

void SoundEffects::keepOnly(const std::set<std::string, std::less<>>& used) {
  std::erase_if(banks_, [&](const auto& entry) { return !used.contains(entry.first); });
}

const audio::EffectBank* SoundEffects::bank(const std::string& folder) {
  if (const auto found = banks_.find(folder); found != banks_.end()) {
    return &found->second;
  }
  if (failedBanks_.contains(folder)) {
    return nullptr;
  }
  auto loaded = audio::EffectBank::load(*files_, folder);
  if (!loaded) {
    core::logWarning(
        "{}", core::formatMessage(messages::SoundBankFailed, folder, loaded.error().message));
    failedBanks_.insert(folder);
    return nullptr;
  }
  return &banks_.emplace(folder, std::move(*loaded)).first->second;
}

std::pair<const std::string*, const audio::EffectBank*>
SoundEffects::bankWith(std::span<const std::string> folders, std::int64_t sound) {
  std::pair<const std::string*, const audio::EffectBank*> first{nullptr, nullptr};
  for (const std::string& folder : folders) {
    const audio::EffectBank* effects = bank(folder);
    if (effects == nullptr) {
      continue;
    }
    if (std::in_range<std::uint32_t>(sound) && effects->has(static_cast<std::uint32_t>(sound))) {
      return {&folder, effects};
    }
    if (first.second == nullptr) {
      first = {&folder, effects};
    }
  }
  return first;
}

bool SoundEffects::firstWarning(std::int64_t slot, std::int64_t sound) {
  return warnedSounds_.emplace(slot, sound).second;
}

} // namespace dwe::session
